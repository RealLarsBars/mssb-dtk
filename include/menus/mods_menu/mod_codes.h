#ifndef __MENUS_MODS_MENU_MOD_CODES_H_
#define __MENUS_MODS_MENU_MOD_CODES_H_

#include "mssbTypes.h"

// The characters of a code. The ones that look alike (I and 1, O and 0) are left out.
#define MOD_CODE_CHARACTERS "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
#define MOD_CODE_LENGTH 20                         // the most characters of a code, without the dashes
#define MOD_CODE_SIZE (MOD_CODE_LENGTH * 5 / 4 + 1) // with the dashes and the end

// Writes the code of the settings (one choice per MOD) to `code`. The less that is changed, the shorter it is.
void modCodes_make(const u8* settings, char* code);

// Reads a code, with or without dashes, into `settings`. FALSE if it has a mistake; then `settings` isn't changed.
BOOL modCodes_read(const char* code, u8* settings);

// Copies a code with a dash after every 4 characters.
void modCodes_addDashes(const char* code, char* out);

#endif // !__MENUS_MODS_MENU_MOD_CODES_H_
