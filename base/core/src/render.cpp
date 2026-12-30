#include "core/render.hpp"

#include "core/atomic.hpp"
#include "core/explanation.hpp"
#include "core/hud.hpp"
#include "core/images.hpp"
#include "core/panel.hpp"
#include "core/play.hpp"
#include "core/view.hpp"
#include "core/widget.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/gfx.hpp"
#include "ol/log.hpp"

namespace ol {

namespace {

constexpr uint32_t white = 0xFFFFFF;

/* Panel layout in stage units at a scale of 100%. */
constexpr float textSize = 34.0F;
constexpr float headingSize = 32.0F;
constexpr float paddingLeft = 13.7F;
constexpr float paddingRight = 17.1F;
constexpr float labelAfterIcon = 72.5F;
constexpr float partIndent = 30.0F; /* of a row that belongs to the one above it */

/* Text for one text field. */
class Html {
  public:
    Html(Align align, const TextSpan &span) {
        TextWriter out(text_);
        writeHtmlLine(out, align, {&span, 1});
    }

    Html(const TextSpan &name, uint32_t slashColor, int32_t position, int32_t count) {
        TextWriter out(text_);
        writeHtmlChoice(out, name, slashColor, position, count);
    }

    [[nodiscard]] const char *text() const { return text_; }

  private:
    char text_[htmlCapacity];
};

double opacity(int32_t percent) {
    return static_cast<double>(percent) * 0.01;
}

/* Text of a bar. */
TextSpan titleSpan(const Theme &theme, const char *text, int32_t size) {
    return {
        .text = text,
        .size = size,
        .color = colorOf(theme, ColoredPart::TitleText),
        .font = titleFontOf(theme),
    };
}

/* How all rows look, whatever their color is. */
struct RowStyle {
    uint32_t heading;
    uint32_t headingLines;
    TextFont font;
};

constexpr float lineHeight = 1.45F; /* of the font size */

/* A line of text goes in the middle of a box. */
Box textLine(const Box &box, int32_t size) {
    return box.moved(0.0F, (box.height - (static_cast<float>(size) * lineHeight)) * 0.5F);
}

/* The place of a line with a smaller text, which stays in the middle. */
Box smallerLine(const Box &line, int32_t size, int32_t smaller) {
    return line.moved(0.0F, static_cast<float>(size - smaller) * lineHeight * 0.5F);
}

int32_t fontSize(const Panel &panel, float size) {
    return static_cast<int32_t>(panel.content * size);
}

/* The objects of one row. */
struct RowObjects {
    gfx::Text label;
    gfx::Text value;
    gfx::Image iconBack;
    gfx::Image icon;
    gfx::Tint iconTint;
    uint32_t iconColor = noColor;

    bool createIcons(const gfx::Object &menu) {
        return iconBack.create(menu) && icon.create(menu) && iconTint.create(icon.object());
    }

    bool createTexts(const gfx::Object &menu) { return label.create(menu) && value.create(menu); }

    void hideIcon() const {
        icon.hide();
        iconBack.hide();
    }

    void hide() const {
        label.setVisible(false);
        value.setVisible(false);
        hideIcon();
    }

    void release() {
        label.release();
        value.release();
        iconBack.release();
        icon.release();
        iconTint.release();
    }

    void updateIcon(const Panel &panel, const Box &box, const Icon &look, uint32_t usualColor);
    void updateHeading(const RowPainter &painter, const RowStyle &style, int32_t index, const ViewRow &row) const;
    void update(const RowPainter &painter, const RowStyle &style, int32_t index, const ViewRow &row);

  private:
    void updateValue(const RowPainter &painter, const RowStyle &style, int32_t index, const ViewRow &row,
                     float labelEnd) const;
    void showChoice(const Box &box, const TextSpan &name, uint32_t slashColor, const ViewRow &row, float space) const;
    void showNumber(const Box &box, const TextSpan &text) const;
};

void showIcon(gfx::Image &image, uint32_t texture, const Box &box) {
    if (texture == 0) {
        image.hide();
        return;
    }
    image.show(iconUrl(texture).text(), texture);
    image.poll();
    image.place(box);
}

/* An icon keeps the color that its item gives it. */
void RowObjects::updateIcon(const Panel &panel, const Box &box, const Icon &look, uint32_t usualColor) {
    const float size = panel.content * 42.75F;
    const Box place = {
        .x = box.x + (panel.scale * 36.7F) - (size * 0.5F),
        .y = box.y + ((box.height - size) * 0.5F),
        .width = size,
        .height = size,
    };
    showIcon(iconBack, look.back, place);
    showIcon(icon, look.texture, place);
    const uint32_t color = look.color != 0 ? look.color : usualColor;
    if (iconColor != color) {
        iconColor = color;
        iconTint.set(color);
    }
}

void RowObjects::updateHeading(const RowPainter &painter, const RowStyle &style, int32_t index,
                               const ViewRow &row) const {
    const Panel &panel = painter.panel();
    const int32_t size = fontSize(panel, headingSize);
    const Html html(Align::Center, {.text = row.label, .size = size, .color = style.heading, .font = style.font});
    label.place(html.text(), textLine(panel.row(index), size));
    value.setVisible(false);
    hideIcon();
    painter.drawHeadingLines(index, label.textWidth(), style.headingLines);
}

/* Shows a name with its position, if it has one, or only one of them when both would cover the label. A long name gets
 * smaller. */
void RowObjects::showChoice(const Box &box, const TextSpan &name, uint32_t slashColor, const ViewRow &row,
                            float space) const {
    const float gap = static_cast<float>(name.size) * 0.4F;
    const auto fits = [&] { return value.textWidth() + gap < space; };
    if (row.choices > 0) {
        value.place(Html(name, slashColor, row.position, row.choices).text(), box);
        if (fits()) {
            return;
        }
    }
    value.place(Html(Align::Right, name).text(), box, name.text[0] != '\0');
    if (fits()) {
        return;
    }
    constexpr float smaller[] = {0.85F, 0.7F, 0.55F};
    for (const float part : smaller) {
        TextSpan small = name;
        small.size = static_cast<int32_t>(static_cast<float>(name.size) * part);
        value.place(Html(Align::Right, small).text(), smallerLine(box, name.size, small.size));
        if (fits()) {
            return;
        }
    }
    if (row.choices == 0) {
        value.setVisible(false);
        return;
    }
    const TextSpan none = {.text = "", .size = name.size, .color = name.color};
    value.place(Html(none, slashColor, row.position, row.choices).text(), box);
    value.setVisible(fits());
}

/* Beside a slider. A long text gets smaller. */
void RowObjects::showNumber(const Box &box, const TextSpan &text) const {
    constexpr float sizes[] = {1.0F, 0.85F, 0.7F, 0.55F};
    for (const float part : sizes) {
        TextSpan span = text;
        span.size = static_cast<int32_t>(static_cast<float>(text.size) * part);
        value.place(Html(Align::Center, span).text(), smallerLine(box, text.size, span.size));
        if (value.textWidth() <= box.width * 0.85F) { /* with some space on both sides */
            return;
        }
    }
}

/* How far from the right edge the sample of a color ends, which leaves room for the control. */
constexpr float sampleEndBeside(Control control) {
    switch (control) {
    case Control::Submenu:
        return 48.0F;
    case Control::Switch:
        return 78.0F;
    case Control::Slider:
        return 95.0F; /* between the slider and its number */
    case Control::Choice:
        return 125.2F; /* between the name and the arrows */
    case Control::None:
        break;
    }
    return paddingRight;
}

constexpr float widestLabel = 0.6F; /* of a row, when a value stands beside it */
constexpr float sampleGap = 14.0F;  /* between the sample and the text beside it */

/* The value and the control. `labelEnd` is where the label ends. */
void RowObjects::updateValue(const RowPainter &painter, const RowStyle &style, int32_t index, const ViewRow &row,
                             float labelEnd) const {
    const Panel &panel = painter.panel();
    const RowColors &colors = painter.colors();
    const int32_t size = fontSize(panel, textSize);
    const TextSpan text = {
        .text = row.value,
        .size = size,
        .color = row.disabled ? colors.quiet : colors.value,
        .font = style.font,
    };
    Box box = textLine(painter.rowBox(index), size);
    const float right = box.right();
    box.width -= panel.scale * paddingRight;
    if (row.sample != noColor) {
        painter.drawSample(index, sampleEndBeside(row.control), row.sample);
        box.width -= row.control == Control::None ? panel.scale * (RowPainter::sampleWidth + sampleGap) : 0.0F;
    }
    switch (row.control) {
    case Control::Submenu:
        painter.drawSubmenuArrow(index);
        if (row.value[0] != '\0') {
            const float sample = row.sample != noColor ? RowPainter::sampleWidth + sampleGap : 0.0F;
            box.width = right - box.x - (panel.scale * (sampleEndBeside(row.control) + sample));
            showChoice(box, text, colors.quiet, row, box.right() - labelEnd);
            return;
        }
        break;
    case Control::Switch:
        painter.drawSwitch(index, row.on, row.fill);
        break;
    case Control::Slider:
        painter.drawSlider(index, labelEnd, row.fill);
        box.width = 2.0F * panel.scale * RowPainter::sliderTextMiddle;
        box.x = right - box.width;
        showNumber(box, text);
        return;
    case Control::Choice:
        painter.drawChoiceArrows(index);
        box.width = right - box.x - (panel.scale * RowPainter::choiceTextEnd);
        showChoice(box, text, colors.quiet, row, box.right() - labelEnd);
        return;
    default:
        break;
    }
    value.place(Html(Align::Right, text).text(), box, row.value[0] != '\0');
}

void RowObjects::update(const RowPainter &painter, const RowStyle &style, int32_t index, const ViewRow &row) {
    const Panel &panel = painter.panel();
    const Box box = painter.rowBox(index);
    const int32_t size = fontSize(panel, textSize);
    const float before = row.isPart ? partIndent : 0.0F;
    const float indent = panel.scale * (before + (row.isIndented ? labelAfterIcon : paddingLeft));
    updateIcon(panel, box.moved(panel.scale * before, 0.0F), row.icon, painter.colors().icon);

    Box text = textLine(box, size);
    text.x += indent;
    text.width -= indent + (panel.scale * paddingRight);
    const TextSpan name = {
        .text = row.label,
        .size = size,
        .color = row.disabled ? painter.colors().quiet : painter.colors().label,
        .font = style.font,
    };
    label.place(Html(Align::Left, name).text(), text);
    const float room = box.width * widestLabel;
    if (row.value[0] != '\0' && label.textWidth() > room) {
        TextSpan small = name;
        small.size = static_cast<int32_t>(static_cast<float>(size) * room / label.textWidth());
        label.place(Html(Align::Left, small).text(), smallerLine(text, size, small.size));
    }
    const float labelEnd = text.x + label.textWidth();
    const float end = row.changed ? painter.drawChangedDot(index, labelEnd) : labelEnd;
    painter.drawMark(index, end, row);
    updateValue(painter, style, index, row, end);
}

/* The three texts of a title bar. */
struct TitleTexts {
    gfx::Text left;
    gfx::Text middle;
    gfx::Text right;

    bool create(const gfx::Object &menu) { return left.create(menu) && middle.create(menu) && right.create(menu); }

    void hide() const {
        left.setVisible(false);
        middle.setVisible(false);
        right.setVisible(false);
    }

    void release() {
        left.release();
        middle.release();
        right.release();
    }

    void place(const Panel &panel, const Theme &theme, const char *leftText, const char *middleText,
               const char *rightText) const;

    /* Where the player is: the title, behind that of the page before it when there is room. */
    void placePath(const Panel &panel, const Theme &theme, const View &view) const;
};

void TitleTexts::place(const Panel &panel, const Theme &theme, const char *leftText, const char *middleText,
                       const char *rightText) const {
    const int32_t size = fontSize(panel, textSize);
    const Box line = textLine(panel.titleBar, size);
    Box leftBox = line;
    leftBox.x += panel.scale * paddingLeft;
    leftBox.width *= 0.4F;
    Box rightBox = line;
    rightBox.x += line.width * 0.6F;
    rightBox.width = (line.width * 0.4F) - (panel.scale * paddingRight);
    const auto html = [&](Align align, const char *text) { return Html(align, titleSpan(theme, text, size)); };
    left.place(html(Align::Left, leftText).text(), leftBox);
    middle.place(html(Align::Center, middleText).text(), line, middleText[0] != '\0');
    right.place(html(Align::Right, rightText).text(), rightBox);
}

void TitleTexts::placePath(const Panel &panel, const Theme &theme, const View &view) const {
    constexpr float gap = 20.0F;
    constexpr float sizes[] = {1.0F, 0.85F, 0.7F, 0.6F};
    const Box line = textLine(panel.titleBar, fontSize(panel, textSize));
    Box box = line;
    box.x += panel.scale * paddingLeft;
    box.width -= panel.scale * (paddingLeft + paddingRight);
    right.place(Html(Align::Right, titleSpan(theme, view.position, fontSize(panel, textSize))).text(), box);
    middle.setVisible(false);
    const float room = box.width - right.textWidth() - (panel.scale * gap);

    if (view.before[0] != '\0') {
        TextSpan spans[] = {
            titleSpan(theme, view.before, fontSize(panel, textSize)),
            titleSpan(theme, "  \u203A  ", fontSize(panel, textSize)),
            titleSpan(theme, view.title, fontSize(panel, textSize)),
        };
        spans[0].color = colorOf(theme, ColoredPart::QuietText);
        spans[1].color = spans[0].color;
        char html[htmlCapacity];
        TextWriter out(html);
        writeHtmlLine(out, Align::Left, spans);
        if (!out.isFull()) {
            left.place(html, box);
            if (left.textWidth() <= room) {
                return;
            }
        }
    }
    for (const float part : sizes) {
        const int32_t size = fontSize(panel, textSize * part);
        Box title = textLine(panel.titleBar, size);
        title.x = box.x;
        title.width = box.width;
        left.place(Html(Align::Left, titleSpan(theme, view.title, size)).text(), title);
        if (left.textWidth() <= room) {
            return;
        }
    }
}

/* What is cut to the shape of a panel. */
struct PanelArt {
    gfx::MaskedLayer layer;
    gfx::Shape bars; /* behind the title and the selected row */
    gfx::Image header;
    bool isReady = false;

    bool create(const gfx::Object &menu) { return layer.create(menu) && bars.create(layer) && header.create(layer); }

    /* Returns whether the panel can be shown. That only waits for the picture the first time: after that, another theme
     * may change it while the panel is on the screen. */
    bool load(uint32_t picture) {
        header.show(headerUrl(picture).text(), picture);
        header.poll();
        isReady = isReady || header.isLoaded();
        return isReady;
    }

    void release() {
        isReady = false;
        header.release();
        bars.releaseShape();
        layer.releaseLayer();
    }
};

/* What one button does. */
struct HintObjects {
    gfx::ButtonIcon icon;
    gfx::Text text;
    float width = 0.0F; /* of the text */
};

/* The picture keeps its shape above a narrower panel, which cuts off what is too wide. */
void showHeader(const gfx::Image &image, const Box &box, const Theme &theme) {
    if (!theme.showsHeader) {
        image.hide();
        return;
    }
    const float width =
        box.height * static_cast<float>(layout::width.initial) / static_cast<float>(headerHeightOf(theme));
    const float extra = width > box.width ? width - box.width : 0.0F;
    image.place({.x = box.x - (extra * 0.5F), .y = box.y, .width = box.width + extra, .height = box.height});
}

/* Behind a text that stands outside of the panel. */
void drawStrip(const gfx::Shape &shape, const Box &box, const Panel &panel, uint32_t color) {
    constexpr double stripAlpha = 0.95; /* the texts are read against a bright sky too */
    shape.drawRound(box, clamp(panel.radius, 0.0F, box.height * 0.5F), color, stripAlpha);
}

/* A message has a color of its own, or red for a problem, and starts bright. */
struct MessageLook {
    explicit MessageLook(const View &view)
        : fill(mixColors(view.message == NoticeKind::Problem ? problemColor : colorOf(view.theme, ColoredPart::Message),
                         white, view.flash * brightest)),
          text(isBright(fill) ? black : white) {}

    static constexpr uint32_t problemColor = 0xC8281E;
    static constexpr uint32_t black = 0x101010;
    static constexpr float brightest = 0.7F;

    uint32_t fill;
    uint32_t text;
};

void drawMessage(const gfx::Shape &shape, const Box &box, const Panel &panel, const MessageLook &look) {
    constexpr double alpha = 0.97;
    shape.drawRound(box, clamp(panel.radius, 0.0F, box.height * 0.5F), look.fill, alpha);
}

/* Everything the menu has in the movie. The game destroys it together with the movie. */
class MenuObjects {
  public:
    /* Builds the objects, unless they are there. The game may still be setting up its HUD, in which case building
     * works a moment later. */
    bool prepare();

    /* The objects are gone with their movie, so they are forgotten rather than released. */
    void forget() { __builtin_memset(static_cast<void *>(this), 0, sizeof *this); }

    /* For when the movie stays. */
    void leave();

    /* Loads what is not there yet. Returns whether the menu can be shown. */
    bool loadImages(const View &view);

    void updateOverlay(const Overlay &overlay);

    /* What the player is told while the menu is closed. */
    void updateMessage(const char *text, const View &view);
    void updateMenu(const View &view);
    void hideMenu() const { menu_.setVisible(false); }

  private:
    void release();

    bool build();
    bool buildBackground();
    bool buildFront();
    bool buildCard();

    void clearPanels() const;
    void drawPanel(const Panel &panel, const PanelArt &art, const Theme &theme) const;
    void updateCategories(const Panel &page, const View &view);
    void updateHints(const Panel &panel, const View &view);
    float placeHints(const Box &line, const View &view, float size);
    void updateCategoryButtons(const Panel &panel, const Theme &theme);
    void drawBars(const gfx::Shape &shape, const Panel &panel, const Theme &theme, List<const ViewRow> rows,
                  float place) const;
    void placePage(const Panel &panel, const Movement &movement) const;
    void updateCard(const Panel &panel, const View &view) const;
    void updateExplanation(const Panel &panel, const View &view);

    gfx::Object root_;
    gfx::Object menu_;
    gfx::Shape shadowShape_;
    gfx::MaskedLayer blurLayer_; /* the blurred scene, cut to the panel */
    gfx::Image blur_;
    gfx::Tint blurTint_;
    gfx::Shape sheet_; /* over the blurred scene */
    PanelArt art_;
    PanelArt categoriesArt_;
    gfx::Object page_; /* the rows, which slide in */
    gfx::Shape marks_; /* the controls on them; see widget.hpp */
    gfx::Shape categoryMarks_;
    gfx::Gradient gradient_;
    gfx::TextShadow textShadow_; /* for texts without anything behind them */
    TitleTexts title_;
    TitleTexts categoriesTitle_;
    HintObjects hints_[Hints::most];
    ExplanationText explanation_;
    gfx::ButtonIcon categoryButtons_[2]; /* L1 and R1 */
    RowObjects rows_[mostRows];
    RowObjects categories_[mostRows];
    gfx::MaskedLayer cardLayer_; /* the bars around the preview picture */
    gfx::Shape cardSheet_;       /* behind the texts, and behind a picture with holes */
    gfx::Text cardTexts_[2];     /* title and caption */
    gfx::Text overlay_[mostOverlayLines];
    gfx::Object messageLayer_; /* with the two below */
    gfx::Shape messageSheet_;
    ExplanationText message_;
    int32_t overlayUsed_ = 0; /* how many lines have had a text; the others show nothing */
    bool ready_ = false;
    uint32_t failures_ = 0; /* how often building it failed */
    uint32_t retryAt_ = 0;  /* the frame */
};

bool MenuObjects::prepare() {
    constexpr uint32_t mostTries = 20;
    constexpr uint32_t retryFrames = 60;
    if (ready_) {
        return true;
    }
    const uint32_t failures = failures_;
    const bool tooEarly = failures > 0 && static_cast<int32_t>(frameNumber() - retryAt_) < 0;
    if (failures >= mostTries || tooEarly) {
        return false;
    }
    ready_ = build();
    if (ready_) {
        log("[ol] gfx ui ready");
        return true;
    }
    forget();
    failures_ = failures + 1;
    retryAt_ = frameNumber() + retryFrames;
    return false;
}

void MenuObjects::leave() {
    if (ready_) {
        root_.removeChild(menu_);
        root_.removeChild(messageLayer_);
        for (const gfx::Text &line : overlay_) {
            root_.removeChild(line);
        }
        release();
    }
    forget();
}

void MenuObjects::release() {
    for (gfx::Text &line : overlay_) {
        line.release();
    }
    for (int32_t i = 0; i < mostRows; i++) {
        rows_[i].release();
        categories_[i].release();
    }
    for (HintObjects &hint : hints_) {
        hint.icon.release();
        hint.text.release();
    }
    for (gfx::ButtonIcon &button : categoryButtons_) {
        button.release();
    }
    for (gfx::Text &text : cardTexts_) {
        text.release();
    }
    cardSheet_.releaseShape();
    cardLayer_.releaseLayer();
    explanation_.release();
    message_.release();
    messageSheet_.releaseShape();
    messageLayer_.release();
    title_.release();
    categoriesTitle_.release();
    textShadow_.release();
    gradient_.release();
    marks_.releaseShape();
    categoryMarks_.releaseShape();
    page_.release();
    art_.release();
    categoriesArt_.release();
    sheet_.releaseShape();
    blurTint_.release();
    blur_.release();
    blurLayer_.releaseLayer();
    shadowShape_.releaseShape();
    menu_.release();
    root_.release();
}

/* What is added first is behind the rest, so the overlay is below the menu. */
bool MenuObjects::build() {
    if (!root_.openRoot() || !menu_.create("flash.display.Sprite") || !textShadow_.create()) {
        log("[ol] gfx root failed");
        return false;
    }
    for (gfx::Text &line : overlay_) {
        if (!line.create(root_, textShadow_)) {
            log("[ol] gfx overlay text failed");
            return false;
        }
    }
    if (!messageLayer_.create("flash.display.Sprite") || !root_.addChild(messageLayer_) ||
        !messageSheet_.create(messageLayer_) || !message_.create(messageLayer_)) {
        log("[ol] gfx message failed");
        return false;
    }
    if (!root_.addChild(menu_) || !buildBackground()) {
        log("[ol] gfx background failed");
        return false;
    }
    if (!buildFront()) {
        log("[ol] gfx rows failed");
        return false;
    }
    if (!buildCard()) {
        log("[ol] gfx preview card failed");
        return false;
    }
    hideMenu();
    return true;
}

bool MenuObjects::buildBackground() {
    constexpr double blurBrightness = 0.45;
    if (!shadowShape_.create(menu_) || !blurLayer_.create(menu_) || !blur_.create(blurLayer_) ||
        !blurTint_.create(blurLayer_) || !sheet_.create(menu_)) {
        return false;
    }
    blurTint_.set(blurBrightness, blurBrightness, blurBrightness);
    blur_.show(urls::blur);

    return categoriesArt_.create(menu_) && art_.create(menu_);
}

/* The icons are behind the marks, and those behind the texts. */
bool buildRows(RowObjects (&rows)[mostRows], gfx::Shape &marks, const gfx::Object &parent) {
    for (RowObjects &row : rows) {
        if (!row.createIcons(parent)) {
            return false;
        }
    }
    if (!marks.create(parent)) {
        return false;
    }
    for (RowObjects &row : rows) {
        if (!row.createTexts(parent)) {
            return false;
        }
    }
    return true;
}

bool MenuObjects::buildFront() {
    if (!page_.create("flash.display.Sprite") || !menu_.addChild(page_) || !buildRows(rows_, marks_, page_) ||
        !buildRows(categories_, categoryMarks_, menu_)) {
        return false;
    }
    if (!gradient_.create() || !title_.create(menu_) || !categoriesTitle_.create(menu_)) {
        return false;
    }
    for (HintObjects &hint : hints_) {
        if (!hint.text.create(menu_)) {
            return false;
        }
    }
    return explanation_.create(menu_);
}

bool MenuObjects::buildCard() {
    return cardLayer_.create(menu_) && cardSheet_.create(cardLayer_) && cardTexts_[0].create(menu_) &&
           cardTexts_[1].create(menu_);
}

bool MenuObjects::loadImages(const View &view) {
    blur_.poll();
    if (view.isWindow) {
        return blur_.isLoaded(); /* the picture of the menu stays for when it comes back */
    }
    const bool hasCategories = view.theme.style == static_cast<int32_t>(MenuStyle::Categories);
    const bool hasPicture = (hasCategories ? categoriesArt_ : art_).load(view.header);
    return hasPicture && blur_.isLoaded();
}

void MenuObjects::clearPanels() const {
    shadowShape_.clear();
    blurLayer_.mask().clear();
    sheet_.clear();
    blur_.place({.x = 0.0F, .y = 0.0F, .width = stageWidth, .height = stageHeight});
}

/* A tinted sheet over the blurred scene, on its border and a soft black shadow that falls slightly downwards. */
void MenuObjects::drawPanel(const Panel &panel, const PanelArt &art, const Theme &theme) const {
    constexpr double alphas[] = {0.07, 0.08, 0.09, 0.10, 0.11, 0.12, 0.13, 0.15};
    const float size = panel.scale * 31.5F;
    const float drop = panel.scale * 3.5F;
    for (int32_t i = 0; i < count(alphas); i++) {
        const float grow = size * (1.0F - (static_cast<float>(i) / static_cast<float>(count(alphas))));
        shadowShape_.drawRound(panel.frame.grown(grow).moved(0.0F, drop), panel.radius + grow, 0, alphas[i]);
    }
    if (const int32_t border = borderOf(theme); border > 0) {
        const float thickness = panel.scale * static_cast<float>(border);
        shadowShape_.drawRound(panel.frame.grown(thickness), panel.radius + thickness,
                               colorOf(theme, ColoredPart::Border));
    }
    blurLayer_.mask().drawRound(panel.frame, panel.radius, white);
    art.layer.mask().clear();
    art.layer.mask().drawRound(panel.frame, panel.radius, white);
    sheet_.drawRound(panel.frame, panel.radius, colorOf(theme, ColoredPart::Background),
                     opacity(backgroundOpacityOf(theme)));
}

/* All hints in the middle of a line. Returns how wide they are together. */
float MenuObjects::placeHints(const Box &line, const View &view, float size) {
    const float iconSize = size * 1.5F;
    const float iconGap = size * 0.35F;
    const float hintGap = size * 1.1F;
    const auto whole = static_cast<int32_t>(size);
    const uint32_t color = colorOf(view.theme, ColoredPart::ButtonText);
    const TextFont font = rowFontOf(view.theme);
    float width = -hintGap;
    for (int32_t i = 0; i < view.hints.count; i++) {
        width += iconSize + iconGap + hints_[i].width + hintGap;
    }
    float x = line.x + ((line.width - width) * 0.5F);
    for (int32_t i = 0; i < view.hints.count; i++) {
        HintObjects &hint = hints_[i];
        const auto &[picture, button, action] = view.hints.list[i];
        const Box icon = {
            .x = x,
            .y = line.y + ((line.height - iconSize) * 0.5F),
            .width = iconSize,
            .height = iconSize,
        };
        const bool hasIcon = hint.icon.show(menu_, picture, icon);
        const TextSpan spans[] = {
            {.text = hasIcon ? "" : button, .size = whole, .color = color, .font = font},
            {.text = hasIcon ? "" : "  ", .size = whole, .color = color, .font = font},
            {.text = action, .size = whole, .color = color, .font = font},
        };
        char html[htmlCapacity];
        TextWriter out(html);
        writeHtmlLine(out, Align::Left, spans);
        const float start = hasIcon ? iconSize + iconGap : 0.0F;
        const Box text = {.x = x + start, .y = line.y, .width = line.width, .height = line.height};
        hint.text.place(html, textLine(text, whole));
        hint.width = hint.text.textWidth();
        x += start + hint.width + hintGap;
    }
    return width;
}

/* The last line of the menu, or a strip as wide as its text at the bottom of the screen. */
void MenuObjects::updateHints(const Panel &panel, const View &view) {
    constexpr float hintSize = 28.0F;
    constexpr float padding = 20.0F;
    for (int32_t i = view.hints.count; i < Hints::most; i++) {
        hints_[i].icon.hide();
        hints_[i].text.setVisible(false);
    }
    if (view.hints.count == 0) {
        return;
    }
    /* The first time finds out how wide the texts are. */
    const float room = panel.hints.width - (2.0F * panel.scale * padding);
    const float size = panel.scale * hintSize;
    placeHints(panel.hints, view, size);
    float width = placeHints(panel.hints, view, size);
    if (width > room) {
        placeHints(panel.hints, view, size * room / width);
        width = placeHints(panel.hints, view, size * room / width);
    }
    if (view.theme.hints == static_cast<int32_t>(HintPlace::ScreenBottom)) {
        Box strip = panel.hints;
        strip.width = width + (2.0F * panel.scale * padding);
        strip.x += (panel.hints.width - strip.width) * 0.5F;
        drawStrip(sheet_, strip, panel, colorOf(view.theme, ColoredPart::ButtonBar));
    }
}

/* The title bar of the categories, with the buttons that go through them at its ends. */
void MenuObjects::updateCategoryButtons(const Panel &panel, const Theme &theme) {
    const float size = panel.content * 46.0F;
    const float padding = panel.scale * paddingLeft;
    const Box &bar = panel.titleBar;
    const Box left = {
        .x = bar.x + padding,
        .y = bar.y + ((bar.height - size) * 0.5F),
        .width = size,
        .height = size,
    };
    const Box right = left.moved(bar.width - size - (2.0F * padding), 0.0F);
    const bool hasLeft = categoryButtons_[0].show(menu_, gfx::ButtonPicture::L1, left);
    const bool hasRight = categoryButtons_[1].show(menu_, gfx::ButtonPicture::R1, right);
    categoriesTitle_.place(panel, theme, hasLeft ? "" : "L1", "Categories", hasRight ? "" : "R1");
}

/* The bar of the selected row lights up when the row was used, or has a line that runs out while it waits for an
 * answer. */
void drawAnswer(const gfx::Shape &shape, const Box &bar, const Panel &panel, const Theme &theme,
                const RowAnswer &answer) {
    constexpr float brightest = 0.45F;
    constexpr float lineHeight = 6.0F;
    const bool isBrightBar = isBright(colorOf(theme, ColoredPart::SelectionLeft));
    const uint32_t color = isBrightBar ? colorOf(theme, ColoredPart::SelectedControls) : white;
    if (answer.flash > 0.0F) {
        shape.drawRound(bar, panel.selectionRadius, color, static_cast<double>(answer.flash * brightest));
    }
    if (answer.mark == Mark::Question) {
        const float height = panel.scale * lineHeight;
        const float space = panel.selectionRadius; /* free at both ends */
        const Box left = {
            .x = bar.x + space,
            .y = bar.bottom() - height,
            .width = (bar.width - (2.0F * space)) * answer.timeLeft,
            .height = height,
        };
        shape.drawRound(left, 0.0F, color, 0.9);
    }
}

/* What is behind the title, the selected row and the button hints. `place` is that of the selected row, or on the way
 * there. */
void MenuObjects::drawBars(const gfx::Shape &shape, const Panel &panel, const Theme &theme, List<const ViewRow> rows,
                           float place) const {
    constexpr float markWidth = 8.0F;
    shape.clear();
    shape.drawRound(panel.titleBar, 0.0F, colorOf(theme, ColoredPart::TitleBar));
    for (int32_t i = 0; i < rows.size(); i++) {
        if (!rows[i].selected) {
            continue;
        }
        const Box bar = panel.selectionAt(place);
        gradient_.setColors({
            .left = colorOf(theme, ColoredPart::SelectionLeft),
            .right = colorOf(theme, ColoredPart::SelectionRight),
        });
        gradient_.place(bar);
        shape.drawRound(bar, panel.selectionRadius, gradient_);
        if (panel.selectionRadius == 0.0F) {
            shape.drawRound({.x = bar.x, .y = bar.y, .width = panel.scale * markWidth, .height = bar.height}, 0.0F,
                            colorOf(theme, ColoredPart::SelectionMark));
        }
        drawAnswer(shape, panel.selectionAt(static_cast<float>(i)), panel, theme, rows[i].answer);
    }
}

/* Thin lines under the header and above the button hints, for a theme that wants them. */
void drawInnerLines(const gfx::Shape &shape, const Panel &panel, const Theme &theme, bool hasHeader, bool hasHints) {
    const float thickness = panel.scale * static_cast<float>(innerLinesOf(theme));
    if (thickness <= 0.0F) {
        return;
    }
    const uint32_t color = colorOf(theme, ColoredPart::Border);
    Box line = panel.titleBar;
    line.height = thickness;
    if (hasHeader) {
        shape.drawRound(line, 0.0F, color);
    }
    line.y = panel.hints.y;
    if (hasHints) {
        shape.drawRound(line, 0.0F, color);
    }
}

void MenuObjects::updateCard(const Panel &panel, const View &view) const {
    constexpr double backdropAlpha = 0.85;
    cardLayer_.setVisible(view.card);
    cardTexts_[0].setVisible(view.card);
    cardTexts_[1].setVisible(view.card);
    if (!view.card) {
        return;
    }
    const Card card(view.theme, panel);
    cardLayer_.mask().clear();
    cardLayer_.mask().drawRound(card.frame, panel.radius, white);
    cardSheet_.clear();
    cardSheet_.drawRound(card.picture, 0.0F, colorOf(view.theme, ColoredPart::Background), backdropAlpha);

    const char *selected = "";
    for (int32_t i = 0; i < view.rowCount; i++) {
        if (view.rows[i].selected) {
            selected = view.rows[i].label;
        }
    }
    const char *const texts[] = {selected, view.title};
    const Box boxes[] = {card.title, card.caption};
    const int32_t size = fontSize(panel, textSize);
    for (int32_t i = 0; i < count(texts); i++) {
        cardSheet_.drawRound(boxes[i], 0.0F, colorOf(view.theme, ColoredPart::TitleBar));
        cardTexts_[i].place(Html(Align::Center, titleSpan(view.theme, texts[i], size)).text(),
                            textLine(boxes[i], size));
    }
}

/* Whether the bar of the selected row covers most of this one, which it may still be on the way to. */
bool isUnder(float bar, int32_t row) {
    const float distance = bar - static_cast<float>(row);
    return distance > -0.5F && distance <= 0.5F;
}

void updateRows(RowObjects (&objects)[mostRows], RowPainter painter, const Theme &theme, List<const ViewRow> rows,
                float bar) {
    const RowStyle style = {
        .heading = colorOf(theme, ColoredPart::HeadingText),
        .headingLines = colorOf(theme, ColoredPart::HeadingLines),
        .font = rowFontOf(theme),
    };
    const RowColors usual = RowColors::of(theme);
    const RowColors selected = RowColors::ofSelected(theme);
    for (int32_t i = 0; i < mostRows; i++) {
        painter.push(i < rows.size() ? rows[i].answer.shift : 0.0F);
        if (i >= rows.size()) {
            objects[i].hide();
        } else if (rows[i].section) {
            painter.use(usual);
            objects[i].updateHeading(painter, style, i, rows[i]);
        } else {
            painter.use(isUnder(bar, i) ? selected : usual);
            objects[i].update(painter, style, i, rows[i]);
        }
    }
}

/* The panel with the first page. Its shapes for the rows join those of the menu. */
void MenuObjects::updateCategories(const Panel &page, const View &view) {
    const List<const ViewRow> rows = {view.categories, view.categoryCount};
    const Panel panel = Panel::ofCategories(view.theme, page, rows.size());
    const bool isShown = rows.size() > 0;
    categoriesArt_.layer.setVisible(isShown);
    if (isShown) {
        drawPanel(panel, categoriesArt_, view.theme);
        showHeader(categoriesArt_.header, panel.header, view.theme);
        drawBars(categoriesArt_.bars, panel, view.theme, rows, view.movement.categoryBar);
        drawInnerLines(categoriesArt_.bars, panel, view.theme, view.theme.showsHeader, false);
        updateCategoryButtons(panel, view.theme);
    } else {
        categoriesTitle_.hide();
        categoryButtons_[0].hide();
        categoryButtons_[1].hide();
    }
    updateRows(categories_, {panel, categoryMarks_, gradient_, view.theme}, view.theme, rows,
               view.movement.categoryBar);
}

/* The texts are not cut at the edge of the panel, so the page only comes a short way and is faint at first. */
void MenuObjects::placePage(const Panel &panel, const Movement &movement) const {
    constexpr float farthest = 56.0F;
    constexpr float faintest = 0.35F;
    const float distance = movement.slide < 0.0F ? -movement.slide : movement.slide;
    page_.set("x", movement.slide * panel.scale * farthest);
    page_.set("alpha", 1.0F - (distance * (1.0F - faintest)));
}

void MenuObjects::updateMenu(const View &view) {
    const Theme &theme = view.theme;
    const List<const ViewRow> rows = {view.rows, view.rowCount};
    const Panel panel(theme, rows.size());
    const bool hasHeader = theme.showsHeader && view.categoryCount == 0;
    const bool hasHints = theme.hints == static_cast<int32_t>(HintPlace::InMenu);
    clearPanels();
    marks_.clear();
    categoryMarks_.clear();
    if (view.isWindow) {
        shadowShape_.drawRound({.width = stageWidth, .height = stageHeight}, 0.0F, 0, dimAlpha);
    }
    updateCategories(panel, view);

    drawPanel(panel, art_, theme);
    drawBars(art_.bars, panel, theme, rows, view.movement.bar);
    if (hasHeader) {
        showHeader(art_.header, panel.header, theme);
    } else {
        art_.header.hide();
    }
    if (hasHints) {
        art_.bars.drawRound(panel.hints, 0.0F, colorOf(theme, ColoredPart::ButtonBar));
    }
    drawInnerLines(art_.bars, panel, theme, hasHeader, hasHints);
    title_.placePath(panel, theme, view);
    updateHints(panel, view);
    updateExplanation(panel, view);
    updateCard(panel, view);

    const RowPainter painter(panel, marks_, gradient_, theme);
    if (theme.showsScrollbar) {
        painter.drawScrollbar(view.movement.scroll, view.total);
    }
    updateRows(rows_, painter, theme, rows, view.movement.bar);
    placePage(panel, view.movement);
    menu_.set("alpha", view.movement.opacity);
    menu_.setVisible(true);
}

void MenuObjects::updateOverlay(const Overlay &overlay) {
    for (int32_t i = 0; i < overlay.count; i++) {
        const auto &[box, html] = overlay.lines[i];
        overlay_[i].place(html, {.x = box.x, .y = box.y, .width = box.width, .height = box.height});
    }
    for (int32_t i = overlay.count; i < overlayUsed_; i++) {
        overlay_[i].setVisible(false);
    }
    if (overlayUsed_ < overlay.count) {
        overlayUsed_ = overlay.count;
    }
}

void MenuObjects::updateExplanation(const Panel &panel, const View &view) {
    if (view.message != NoticeKind::None) {
        const MessageLook look(view);
        drawMessage(sheet_, explanation_.showMessage(view.explanation, panel, view.theme, look.text), panel, look);
        return;
    }
    const Box strip = explanation_.show(view.explanation, panel, view.theme);
    if (strip.height > 0.0F) {
        drawStrip(sheet_, strip, panel, colorOf(view.theme, ColoredPart::ExplanationBar));
    }
}

void MenuObjects::updateMessage(const char *text, const View &view) {
    const Panel panel(view.theme, 1);
    const MessageLook look(view);
    const Box strip = message_.showAlone(text, panel, view.theme, look.text);
    messageSheet_.clear();
    if (strip.height > 0.0F) {
        drawMessage(messageSheet_, strip, panel, look);
    }
}

/* Render-thread state. The view is too large for that thread's stack. */
MenuObjects objects;
View view = {};

/* Shared with the tick. */
Atomic<bool> complete; /* all images were there in the last render */
Atomic<uint32_t> lastRender;
Atomic<bool> isToLeave;
Atomic<bool> hasLeft;

void dropObjects() {
    complete.store(false);
    objects.forget();
    for (const Feature *feature : menuDefinition.features) {
        if (feature->hudGone) {
            feature->hudGone();
        }
    }
}

void renderFeatures() {
    for (const Feature *feature : menuDefinition.features) {
        if (feature->render) {
            feature->render();
        }
    }
}

void takeOutOfHud() {
    complete.store(false);
    for (const Feature *feature : menuDefinition.features) {
        if (feature->leaveHud) {
            feature->leaveHud();
        }
    }
    objects.leave();
    hasLeft.store(true);
}

} // namespace

void resetRendering() {
    gfx::init();
    resetHud();
    dropObjects();
    lastRender.store(0);
    isToLeave.store(false);
    hasLeft.store(false);
}

void leaveHud() {
    isToLeave.store(true);
}

bool hasLeftHud() {
    return hasLeft.load();
}

bool isRenderReady() {
    constexpr uint32_t staleFrames = 30; /* without a HUD render, after which the menu counts as off screen */
    return complete.load() && frameNumber() - lastRender.load() <= staleFrames;
}

void renderMenu(const void *holder) {
    void *movie = holder ? selectHud(holder, dropObjects) : nullptr;
    gfx::setMovie(movie);
    if (isToLeave.load()) {
        if (movie && !hasLeft.load()) {
            takeOutOfHud();
        }
        return;
    }
    if (!movie || !objects.prepare() || !copyView(view)) {
        return;
    }
    renderFeatures();
    /* The game clears its GFx display list every frame, so everything is set again on every render,
     * not only when it changes. Otherwise it flashes for a single frame and disappears. */
    const bool loaded = objects.loadImages(view);
    if (loaded) {
        lastRender.store(frameNumber());
        if (!complete.exchange(true)) {
            log("[ol] gfx menu ready");
        }
    }
    objects.updateOverlay(view.overlay);
    const bool hasMenu = view.movement.opacity > 0.0F;
    objects.updateMessage(hasMenu || isGamePaused() ? "" : view.explanation, view);
    if (!hasMenu || !loaded || isGamePaused()) {
        objects.hideMenu();
        return;
    }
    objects.updateMenu(view);
    if (view.hasPicture) {
        restorePreview(view.picture);
    }
}

} // namespace ol
