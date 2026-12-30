#pragma once

#include "core/nav.hpp"

/* What the menu shows on a row after the player used it; see ol/feedback.hpp. */

namespace ol {

enum class Mark : uint8_t { None, Working, Done, Question };

/* How a row looks right now. */
struct RowAnswer {
    Mark mark = Mark::None;
    float markAlpha = 1.0F;
    float flash = 0.0F;    /* how bright it is lit, 1 at first */
    float shift = 0.0F;    /* to the side, in stage units at a scale of 100% */
    float turn = 0.0F;     /* of the circle, in radians */
    float timeLeft = 0.0F; /* to answer the question, 1 at first */
};

void resetFeedback();

/* After the navigation: what the player did in this frame. */
void answerUse(const NavigationEvents &events);

/* Every frame, after that. */
void updateFeedback(float seconds);

/* Whether the row that was used in this frame only asked whether the player is sure. */
bool isQuestionAsked();

RowAnswer answerOf(const Page &page, int32_t row);

} // namespace ol
