#pragma once

#include "core/panel.hpp"
#include "ol/gfx.hpp"

namespace ol {

struct ViewRow;

/* Draws the shapes on the rows: switches, sliders, arrows and the lines beside headings. */
class RowPainter {
  public:
    /* Distances from the panel's right edge, in stage units at a scale of 100%. */
    static constexpr float choiceTextEnd = 161.7F;
    static constexpr float sliderTextMiddle = 56.7F;
    static constexpr float sampleWidth = 27.0F;

    struct Colors {
        uint32_t accent;
        uint32_t arrows;
    };

    /* The gradient has the colors of the controls, of which the accent is one. */
    RowPainter(const Panel &panel, const gfx::Shape &shape, const gfx::Gradient &gradient, const Colors &colors)
        : panel_(panel), shape_(shape), gradient_(gradient), colors_(colors) {}

    [[nodiscard]] const Panel &panel() const { return panel_; }

    /* The box of a row, which its answer may push to the side. */
    [[nodiscard]] Box rowBox(int32_t row) const { return panel_.row(row).moved(shift_, 0.0F); }

    /* What is drawn from now on is pushed to the side. */
    void push(float distance) { shift_ = panel_.scale * distance; }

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
    void drawHeadingLines(int32_t row, float textWidth) const;

    /* Beside the panel, on pages with more rows than it shows. */
    void drawScrollbar(float scroll, int32_t total) const;

  private:
    [[nodiscard]] float rightEdge(float distance) const {
        return panel_.frame.right() - (panel_.scale * distance) + shift_;
    }

    [[nodiscard]] float middleOf(int32_t row) const {
        const Box box = panel_.row(row);
        return box.y + (box.height * 0.5F);
    }

    void drawArrow(int32_t row, float distance, float width, float height, float thickness) const;
    void drawOutline(const Box &box, float radius) const;
    void drawGradient(const Box &box, float radius, float turn = 0.0F) const;

    const Panel &panel_;
    const gfx::Shape &shape_;
    const gfx::Gradient &gradient_;
    Colors colors_;
    float shift_ = 0.0F;
};

} // namespace ol
