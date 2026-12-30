#ifndef __MODS_CARD_NOTICE_H_
#define __MODS_CARD_NOTICE_H_

#include "main/mods/mod_save.h"

// A window with a question about the memory card, for what the game has no message for. Any controller can answer it,
// in the menus and after a match.

typedef enum CARD_NOTICE_ANSWER {
    CARD_NOTICE_NONE, // not yet
    CARD_NOTICE_TRY_AGAIN,
    CARD_NOTICE_SAVE_HERE,
    CARD_NOTICE_FORMAT,
    CARD_NOTICE_YES,
    CARD_NOTICE_LEAVE, // B too
} CARD_NOTICE_ANSWER;

#define CARD_NOTICE_CHOICES 3

typedef struct CardNotice {
    const char* title;
    const char* text; // lines with \n between them
    struct {
        CARD_NOTICE_ANSWER answer; // CARD_NOTICE_NONE after the last one
        const char* name;
    } choices[CARD_NOTICE_CHOICES];
} CardNotice;

void cardNotice_open(const CardNotice* notice);
void cardNotice_openForOwner(SAVE_OWNER owner); // of the card that a save would go to
CARD_NOTICE_ANSWER cardNotice_getAnswer(void);  // every frame until there is one. The window closes by itself

#endif // !__MODS_CARD_NOTICE_H_
