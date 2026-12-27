#ifndef __MODS_STADIUM_NAMES_H_
#define __MODS_STADIUM_NAMES_H_

#include "mssbTypes.h"

// The stadiums as a list to go through with left and right, for the menu font.

#define STADIUM_RANDOM (-1)

// The name of a STADIUM_ID, a new park (new_parks.h) or STADIUM_RANDOM.
const char* stadiumNames_get(int stadium);

// The one before or after it (-1 or 1), in the order of the stadium select screen. RANDOM is in the list too.
int stadiumNames_getNext(int stadium, int direction);

#endif // !__MODS_STADIUM_NAMES_H_
