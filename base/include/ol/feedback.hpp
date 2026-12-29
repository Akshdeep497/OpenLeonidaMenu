#pragma once

#include "ol/types.hpp"

/*
 * What the player sees after using a row. The menu does most of it by itself: the row lights up, a circle turns on it
 * until what was asked for is there (a vehicle, a person, clothes, a teleport), and then it has a check mark. For what
 * is done at once, the circle turns for a moment too.
 *
 * Only the menu item knows when something went wrong:
 *
 *     if (!vehicle) {
 *         showProblem("There is no vehicle near you.");
 *         return;
 *     }
 */

namespace ol {

/* Like showHelp, for why something did not work. The row that was used shakes and gets no check mark. */
bool showProblem(const char *text);

/* Keeps the circle on the row that was used, for work that the menu does not know about. Call it every frame until it
 * is done. */
void showWorking();

/* For an action that cannot be undone, so its first press only asks:
 *
 *     SecondPress really;
 *
 *     void deleteAll() {
 *         if (really.confirms("Delete all saved cars?")) {
 *             ...
 *         }
 *     }
 */
class SecondPress {
  public:
    /* True for a press that comes soon after another one for the same thing, which has a number when there are several.
     * Shows the question for the others. */
    bool confirms(const char *question, int32_t thing = 0);

  private:
    uint32_t askedAt_ = 0; /* a paced frame, counted from 1, or 0 */
    int32_t askedFor_ = 0;
};

} // namespace ol
