#ifndef __MENUS_MODS_MENU_SEASON_AWARDS_H_
#define __MENUS_MODS_MENU_SEASON_AWARDS_H_

#include "menus/mods_menu/season.h"

// The awards of the season (season_menu.h). During the season its page shows who would get them now.

typedef enum _AWARD {
    AWARD_PLAYER, // the MVP
    AWARD_PITCHER,
    AWARD_FINALS, // the MVP of the final, from the champion's team
    AWARD_COUNT
} AWARD;

#define AWARD_NOBODY 0xFF

// The history keeps these.
typedef struct SeasonAward {
    u8 character; // CHAR_ID, or AWARD_NOBODY
    u8 kind;      // CARD_KIND
    u8 team;      // in season.teams. In the history, the place in the standings
    u8 isPitcher;
    u16 average; // batting average in thousandths, or earned run average in hundredths
    u8 first;    // home runs, or wins
    u8 second;   // runs batted in, or strikeouts
} SeasonAward;

void seasonAwards_find(AWARD award, SeasonAward* result);

const char* seasonAwards_getName(AWARD award);
void seasonAwards_writeStats(const SeasonAward* award, char* text); // like ".345, 12 HR, 30 RBI"
void seasonAwards_draw(void);

#endif // !__MENUS_MODS_MENU_SEASON_AWARDS_H_
