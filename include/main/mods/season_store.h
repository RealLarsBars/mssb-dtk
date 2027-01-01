#ifndef __MODS_SEASON_STORE_H_
#define __MODS_SEASON_STORE_H_

#include "main/mods/card_box.h"
#include "main/mods/tournament.h"

// A season of 2 to 12 teams, on the main menu's Tournament page. Everyone in a group plays everyone else a number of times,
// and the best teams go on to the playoffs. Each person has a team and plays its games in any order. The games between CPU
// teams get a result by themselves. The teams are fixed, or everybody opens card packs during the season and builds a new
// team for each game. The rules are in menus/mods_menu/season.h, and the screens in menus/mods_menu/season_menu.h.
//
// A match has no room for all of it, so the season stays in the audio memory. The menus take it from there, and a match only
// leaves its result, which the menus put in the season afterwards.

#define SEASON_MOST_TEAMS 12
#define SEASON_MOST_GROUPS 4
#define SEASON_FEWEST_IN_GROUP 3 // if there are more groups than one
#define SEASON_MOST_DAYS 33
#define SEASON_MOST_GAMES_PER_DAY 8 // with those in which somebody rests: two in each of four groups of three
#define SEASON_MOST_PLAYOFF_GAMES 14
#define SEASON_MOST_PACKS 28 // of a team. After that, new cards take the place of its weakest ones
#define SEASON_PACK_CARDS 5
#define SEASON_TEAM_CARDS 15 // from which a team picks its nine
#define SEASON_NOT_PLAYED 0xFF

typedef enum _SEASON_PLAYOFFS {
    SEASON_PLAYOFFS_NONE, // the best record wins
    SEASON_PLAYOFFS_KNOCKOUT,
    SEASON_PLAYOFFS_LADDER, // the last two play, and each winner plays the next better team
    SEASON_PLAYOFFS_DOUBLE, // each team is only out after two losses
    SEASON_PLAYOFFS_COUNT
} SEASON_PLAYOFFS;

// Until when the teams can trade their cards
typedef enum _SEASON_TRADES {
    SEASON_TRADES_NONE,
    SEASON_TRADES_HALF, // of the days before the playoffs
    SEASON_TRADES_LATE, // two thirds of them
    SEASON_TRADES_PLAYOFFS,
    SEASON_TRADES_COUNT
} SEASON_TRADES;

typedef struct SeasonRules {
    u8 teamCount; // 0: there is no season
    u8 groups;
    u8 rounds;       // how often everyone plays everyone in their group
    u8 playoffs;     // SEASON_PLAYOFFS
    u8 playoffTeams; // one of season_getPlayoffSizes
    u8 winsNeeded;   // the most that a round of the playoffs takes. All of them, if SeasonMatchRules has nothing else
    u8 hasCards;
    u8 firstPacks; // before the first game
    u8 gamePacks;  // after each game of a team before the playoffs
    u8 stadiums;   // how many there were when it began, so that a new one doesn't change the schedule. 0: 8
    u8 trades;     // SEASON_TRADES, plus 1. 0: a season from before there were trades
    u8 spare;
} SeasonRules;

typedef enum _SEASON_ROUND {
    SEASON_ROUND_FIRST, // all rounds before the semifinals
    SEASON_ROUND_SEMIFINAL, // whose winners play in the final
    SEASON_ROUND_FINAL,
    SEASON_ROUND_COUNT
} SEASON_ROUND;

// How its games are played. They can change during the season.
typedef struct SeasonMatchRules {
    u8 innings; // before the playoffs. 0: a season from before there were these, which goes by the Mods menu
    u8 playoffInnings;
    u8 mercyRuns; // the lead that ends a game. 0: none does
    u8 hasRunner; // on second in extra innings before the playoffs
    u8 hasPlayoffRunner;
    u8 winsNeeded[SEASON_ROUND_COUNT]; // 0: SeasonRules.winsNeeded
} SeasonMatchRules;

typedef struct SeasonGame {
    u8 runs[2]; // of the team that bats first and the one at home, or SEASON_NOT_PLAYED
} SeasonGame;

typedef struct SeasonPlayoffGame {
    u8 wins[2]; // of the lower and the better team
    u8 runs[2]; // in the last game between them
} SeasonPlayoffGame;

// What a player of a team has done before the playoffs. All teams share the room for these.
typedef struct SeasonStats {
    u32 player : 9; // the CHAR_ID, or with cards the number and the kind of the card (SEASON_CARD). Then plus 1. 0: free
    u32 team : 4;
    u32 games : 6;
    u32 pitchingWins : 6;
    u32 steals : 7;
    u32 atBats : 10;
    u32 hits : 9;
    u32 homeRuns : 8;
    u32 : 5;
    u32 runsBattedIn : 9;
    u32 runs : 9;
    u32 outsPitched : 11;
    u32 : 3;
    u32 earnedRuns : 9;
    u32 strikeouts : 10; // as the pitcher
    u32 : 13;
} SeasonStats;

#define SEASON_MOST_STATS 180
#define SEASON_CARD(number, kind) ((number) + (kind) * CARD_COUNT)

typedef struct SeasonPack {
    u8 numbers[SEASON_PACK_CARDS];
    u8 kinds[2]; // three bits for each card
} SeasonPack;

// The cards that a team has pulled in this season. They aren't those of the profile.
typedef struct SeasonCards {
    SeasonPack packs[SEASON_MOST_PACKS];
    u8 players[SEASON_TEAM_CARDS]; // the team of the last game: places in all of its cards
    s8 order[PLAYERS_PER_TEAM];    // places in `players`
    u8 hasTeam;
} SeasonCards;

typedef struct SeasonTeam {
    char name[SAVED_TEAM_NAME_LENGTH + 1];
    u8 player;   // TOURNAMENT_PLAYER
    u8 owner;    // the profile plus 1, or 0 for a guest
    u8 packs;    // that it has opened
    u8 newPacks; // that wait to be opened
    u8 hasKeepsake; // its owner has kept a card of it for good
    u8 otherHands[2]; // a bit for each of SeasonCards.players who bats with the other hand, for a team without a profile
    union {
        SavedTeam fixed;
        SeasonCards cards;
    } u;
} SeasonTeam;

#define SEASON_END_BYTES 3 // up to a multiple of 32

typedef struct Season {
    SeasonRules rules;
    u8 day; // the chosen game: its day, which doesn't matter in the playoffs, and its number there
    u8 game;
    u8 firstSide;    // the side of it that is the match's first team
    u8 isInPlayoffs; // or they are over
    u8 isRewarded;   // the profiles have what they won
    u8 moves;        // how often it went to another memory card
    u16 id;          // so that two copies of it aren't taken for two seasons
    u8 seeds[SEASON_MOST_TEAMS]; // the teams from the best down, once the playoffs begin
    SeasonGame games[SEASON_MOST_DAYS][SEASON_MOST_GAMES_PER_DAY];
    SeasonPlayoffGame playoffs[SEASON_MOST_PLAYOFF_GAMES];
    SeasonTeam teams[SEASON_MOST_TEAMS]; // the first group's, then the next one's
    SeasonStats stats[SEASON_MOST_STATS];
    SeasonMatchRules matchRules;
    u8 skipped; // games of people that they simulated or forfeited
    u8 end[SEASON_END_BYTES];
} Season;

// ---- What came after the first seasons ----

#define SEASON_MOST_FINAL_STATS 24
#define SEASON_HISTORY_BYTES 1024
#define SEASON_MOST_IMPORTED 6

typedef struct SeasonExtras {
    SeasonStats finals[SEASON_MOST_FINAL_STATS]; // what the players have done in the final
    u16 pastSeasons; // how many there have been, also those that the history has no room for any more
    u16 historyBytes; // that are used
    u32 imported[SEASON_MOST_IMPORTED]; // the ids of the last games from outside (recent_games.h)
    u8 spare[4];
    u8 history[SEASON_HISTORY_BYTES]; // menus/mods_menu/season_history.h
} SeasonExtras;

// What a match has to know about its game, and what it leaves
typedef struct SeasonMatch {
    u8 day;
    u8 game;
    u8 hasCards;
    u8 isOver; // the season doesn't have the result yet
    s8 winner; // by the match's teams, as all of these
    u8 runs[TEAMS_PER_GAME];
    u8 spare;
    SeasonStats stats[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
} SeasonMatch;

extern SeasonMatch seasonMatch;

void seasonStore_endMatch(int winner, int runs0, int runs1);

BOOL seasonStore_exists(void);
int seasonStore_getVersion(void); // another number each time that the season is not the one that the menus have
void seasonStore_take(Season* season);
void seasonStore_put(Season* season);
void seasonStore_takeExtras(SeasonExtras* extras);
void seasonStore_putExtras(SeasonExtras* extras);

// ---- The save file ----

#define SEASON_MAGIC 'SSN3'

typedef struct SeasonSave {
    u32 magic;
    u8 spare[28]; // the next one starts on a multiple of 32, for the copying
    Season season;
    SeasonMatch match; // if the season doesn't have it yet
    u8 spare2[24];
    SeasonExtras extras; // the first ones end before this
} SeasonSave;

#define SEASON_FIRST_SAVE_BYTES OFFSET_OF(SeasonSave, spare2)

// Copies one that may be without its last part. FALSE: it isn't one
BOOL season_copySave(SeasonSave* save, const u8* bytes, int size);

void season_noteChange(void); // seasonStore_put doesn't
BOOL season_isSaveNeeded(void);
void season_noteSaved(void);

// `bytes` is on a multiple of 32. A write can have the history without a season.
int season_write(u8* bytes, int size); // returns how much it wrote, or 0 if there is no season
void season_read(const u8* bytes, int size);

#endif // !__MODS_SEASON_STORE_H_

