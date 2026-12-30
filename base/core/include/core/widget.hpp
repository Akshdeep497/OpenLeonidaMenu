#pragma once

#include "core/panel.hpp"
#include "ol/gfx.hpp"

namespace ol {

struct ViewRow;

/* The colors of what is on a row. The selected one has others, as its bar may be bright. */
struct RowColors {
    uint32_t surface; /* what is behind it */
    uint32_t label;
    uint32_t value; /* and the arrows */
    uint32_t controls;
    uint32_t icon;
    uint32_t quiet; /* what matters less */

    static RowColors of(const Theme &theme);
    static RowColors ofSelected(const Theme &theme);
};

/* Draws the shapes on the rows: switches, sliders, arrows and the lines beside headings. */
class RowPainter {
  public:
    /* Distances from the end of the row, in stage units at a scale of 100%. */
    static constexpr float choiceTextEnd = 161.7F;
    static constexpr float sliderTextMiddle = 56.7F;
    static constexpr float sampleWidth = 27.0F;

    RowPainter(const Panel &panel, const gfx::Shape &shape, const gfx::Gradient &gradient, const Theme &theme)
        : panel_(panel), shape_(shape), gradient_(gradient), colors_(RowColors::of(theme)),
          isRound_(controlShapeOf(theme) == ControlShape::Round) {}

    [[nodiscard]] const Panel &panel() const { return panel_; }
    [[nodiscard]] const RowColors &colors() const { return colors_; }

    /* For what is drawn from now on. */
    void use(const RowColors &colors) { colors_ = colors; }

    /* What is drawn from now on is pushed to the side. */
    void push(float distance) { shift_ = panel_.scale * distance; }

    /* The box of a row, which its answer may push to the side. A bar that does not reach the edges has it inside. */
    [[nodiscard]] Box rowBox(int32_t row) const;

    /* Where a row without a control has a mark or a button. */
    [[nodiscard]] Box endOf(int32_t row, float size) const;

    /* At the right end of a row without a control, or else after its label. */
    void drawMark(int32_t row, float labelEnd, const ViewRow &look) const;

    void drawSubmenuArrow(int32_t row) const;
    void drawChoiceArrows(int32_t row) const;
    /* `place` is how far the knob is to the right, 0 to 1. */
    void drawSwitch(int32_t row, bool on, float place) const;

    /* A dot after the label. Returns where it ends. */
    [[nodiscard]] float drawChangedDot(int32_t row, float labelEnd) const;

    /* A sample of a color. `distance` is where it ends. */
    void drawSample(int32_t row, float distance, uint32_t color) const;

    /* The slider becomes shorter when the label, which ends at labelEnd, needs its place. */
    void drawSlider(int32_t row, float labelEnd, float fill) const;
    void drawHeadingLines(int32_t row, float textWidth, uint32_t color) const;

    /* Beside the panel, on pages with more rows than it shows. */
    void drawScrollbar(float scroll, int32_t total) const;

  private:
    [[nodiscard]] float rightEdge(int32_t row, float distance) const {
        return rowBox(row).right() - (panel_.scale * distance);
    }

    [[nodiscard]] float middleOf(int32_t row) const {
        const Box box = panel_.row(row);
        return box.y + (box.height * 0.5F);
    }

    void drawArrow(int32_t row, float distance, float width, float height, float thickness) const;

    const Panel &panel_;
    const gfx::Shape &shape_;
    const gfx::Gradient &gradient_; /* of the lines beside headings */
    RowColors colors_;
    bool isRound_;
    float shift_ = 0.0F;
};

} // namespace ol
