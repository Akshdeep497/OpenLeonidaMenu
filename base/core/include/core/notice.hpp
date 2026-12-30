#pragma once

/*
 * A message to the player. For a few seconds it stands where the selected row is explained, or where the menu would
 * start while that is closed. A new one takes the place of the last. The help texts of the game wait for each other
 * instead, so they would come too late for something done often.
 */

namespace ol {

void showNotice(const char *text, float seconds = 4.0F);

/* nullptr when there is none any more. */
const char *currentNotice();
void endNotice();

/* The player went on to another row. The message goes, unless it only just came. */
void endReadNotice();

/* Ends it with the menu it stood under, unless it only came as the menu closed. */
void endNoticeOfMenu();

} // namespace ol
