#include "menus/mods_menu/mod_codes.h"
#include "main/mods/mod_settings.h"
#include "string.h"

// A code is one big number, 5 bits to a character. The first two characters are a check, so that a typing mistake gives
// an error instead of other settings. The rest holds each mod's distance from the original game's choice, with the newest
// mods of modsByAge in the high digits. That keeps old codes good when mods are added: the new ones are as in the original game.
// For the same reason a number in codeRooms must never change once codes are out.

#define BASE 32
#define CHECK_LENGTH 2
#define NUMBER_LENGTH (MOD_CODE_LENGTH - CHECK_LENGTH)
#define CHECK_RANGE (BASE * BASE)

// How many choices a code has room for, in the order of modsByAge: the ones there are now, and some to grow.
static const u8 codeRooms[MODS_EVER_MADE] = {
    9, 21, 3, 3, 7, 2, 2, 3, 3, 3, 2, 3, 3, 3, 2, 2, 4, 3, 2, 3, 2, 5, 2, 2, 2, 2, 5, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 3, 4, 2, 2, 2, 5, 2, 2,
};

static const char codeCharacters[] = MOD_CODE_CHARACTERS;

// How far the mod that was made as number `age` is from the original choice.
static int getDistance(int age, const u8* settings) {
    int mod = modsByAge[age];

    if (mod == MOD_BUILT_IN) {
        return 0;
    }
    return (settings[mod] - mods_getOriginalChoice((MOD)mod) + codeRooms[age]) % codeRooms[age];
}

static int getCheck(const u8* distances) {
    u32 check = 0x155;
    int i;

    for (i = 0; i < MODS_EVER_MADE; i++) {
        // Mods at their original choice don't count, for the codes from before a mod was added.
        if (distances[i] != 0) {
            check = (check * 37 + i * 53 + distances[i] * 7 + 11) % 1021;
        }
    }
    return check;
}

void modCodes_make(const u8* settings, char* code) {
    u8 digits[NUMBER_LENGTH];
    u8 distances[MODS_EVER_MADE];
    char plain[MOD_CODE_LENGTH + 1];
    int check;
    int length = 0;
    int i;
    int j;

    memset(digits, 0, sizeof(digits));
    for (i = MODS_EVER_MADE - 1; i >= 0; i--) {
        int carry = distances[i] = getDistance(i, settings);

        for (j = 0; j < NUMBER_LENGTH; j++) {
            carry += digits[j] * codeRooms[i];
            digits[j] = carry % BASE;
            carry /= BASE;
            if (digits[j] != 0 && length <= j) {
                length = j + 1;
            }
        }
    }
    check = getCheck(distances);
    plain[0] = codeCharacters[check / BASE];
    plain[1] = codeCharacters[check % BASE];
    for (i = 0; i < length; i++) {
        plain[CHECK_LENGTH + i] = codeCharacters[digits[i]];
    }
    plain[CHECK_LENGTH + length] = '\0';
    modCodes_addDashes(plain, code);
}

static int getDigit(char character) {
    int i;

    for (i = 0; i < BASE; i++) {
        if (codeCharacters[i] == character) {
            return i;
        }
    }
    return -1;
}

BOOL modCodes_read(const char* code, u8* settings) {
    u8 digits[MOD_CODE_LENGTH];
    u8 result[MOD_COUNT];
    u8 distances[MODS_EVER_MADE];
    int length = 0;
    int i;
    int j;

    memset(digits, 0, sizeof(digits));
    for (; *code != '\0'; code++) {
        int digit;

        if (*code == '-') {
            continue;
        }
        digit = getDigit(*code);
        if (digit < 0 || length == MOD_CODE_LENGTH) {
            return FALSE;
        }
        digits[length++] = digit;
    }
    if (length < CHECK_LENGTH) {
        return FALSE;
    }

    for (i = 0; i < MODS_EVER_MADE; i++) {
        int mod = modsByAge[i];
        int rest = 0;

        for (j = MOD_CODE_LENGTH - 1; j >= CHECK_LENGTH; j--) {
            rest = rest * BASE + digits[j];
            digits[j] = rest / codeRooms[i];
            rest %= codeRooms[i];
        }
        distances[i] = rest;
        if (mod == MOD_BUILT_IN) {
            continue; // an old code can have it at any choice
        }
        result[mod] = (rest + mods_getOriginalChoice((MOD)mod)) % codeRooms[i];
        if (result[mod] >= mods_getChoiceCount((MOD)mod)) {
            return FALSE;
        }
    }
    for (i = CHECK_LENGTH; i < MOD_CODE_LENGTH; i++) {
        if (digits[i] != 0) {
            return FALSE; // it has mods that this version doesn't know
        }
    }
    if (getCheck(distances) != digits[0] * BASE + digits[1]) {
        return FALSE;
    }
    memcpy(settings, result, sizeof(result));
    return TRUE;
}

void modCodes_addDashes(const char* code, char* out) {
    int i;

    for (i = 0; code[i] != '\0'; i++) {
        if (i != 0 && i % 4 == 0) {
            *out++ = '-';
        }
        *out++ = code[i];
    }
    *out = '\0';
}
