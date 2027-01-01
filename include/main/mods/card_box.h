#ifndef __MODS_CARD_BOX_H_
#define __MODS_CARD_BOX_H_

#include "main/mods/profiles.h"
#include "game/character_stats.h"

// The box of the card packs game: 98 cards that both teams pull from, so a card that somebody has is gone for the other.
// Each team opens packs and plays with nine of its cards. The screens are in menus/mods_menu/card_packs_menu.h.

#define CARD_COUNT 98 // the numbers are in the save file, so new cards go at the end
#define PACK_SIZE 5
#define PACKS_PER_TEAM 3
#define TEAM_CARDS (PACK_SIZE * PACKS_PER_TEAM)

// What a card adds to its player's stats. The better kinds are very rare.
typedef enum _CARD_KIND { CARD_NORMAL, CARD_FOIL, CARD_IN_FORM, CARD_ALL_STAR, CARD_LEGEND, CARD_KIND_COUNT } CARD_KIND;

// What the characters are good at. The better kinds of a card build on two of these.
typedef enum _CARD_STRENGTH {
    STRENGTH_POWER,
    STRENGTH_CONTACT,
    STRENGTH_PITCHING,
    STRENGTH_GLOVE,
    STRENGTH_SPEED,
    CARD_STRENGTH_COUNT
} CARD_STRENGTH;

typedef struct CardBoost {
    u8 strengths[2]; // CARD_STRENGTH
    u8 amounts[CARD_STRENGTH_COUNT]; // how much each one goes up
    u32 plays[2];    // FIELDING_ABILITIES that the player learns, or 0
    u8 starSwing;    // REGULAR_STAR_SWING that it gets instead of a bad one, or REGULAR_STAR_SWING_NONE
} CardBoost;

typedef struct Card {
    u8 number; // of the 98, in the order of tools/mods/cards/card_pictures.py
    u8 kind; // CARD_KIND
} Card;

#define NO_CARD (-1)

// Every kind of a card counts as a card of its own in the collections and the stats.
#define ALL_CARDS (CARD_COUNT * CARD_KIND_COUNT)
#define CARD_SET_BYTES ((ALL_CARDS + 7) / 8)

BOOL cardSet_has(const u8* set, int number, CARD_KIND kind); // a set has a bit for each of ALL_CARDS
void cardSet_add(u8* set, int number, CARD_KIND kind);
void cardSet_remove(u8* set, int number, CARD_KIND kind);
int cardSet_count(const u8* set, CARD_KIND kind);

// The cards whose players bat with their other hand. All kinds of a card have the same bit, the one of CARD_NORMAL.
#define HAND_SET_BYTES ((CARD_COUNT + 7) / 8)

// A team in a game with card packs. It stays until the end of a series, for the next game's lineup.
typedef struct CardTeam {
    char name[PROFILE_NAME_LENGTH + 1];
    u8 isHuman;
    u8 count;   // of its cards
    s8 profile; // or PROFILE_NONE
    Card cards[TEAM_CARDS];
    u8 places[TEAM_CARDS];     // where main/mods/card_pictures.h has them
    s8 spots[TEAM_CARDS];      // the card at each FIELDING_POSITION, then those on the bench. NO_CARD until they are picked
    s8 order[PLAYERS_PER_TEAM]; // the cards of the nine as they bat
    u8 isOrdered;               // the player changed the batting order, so it stays
    u8 otherHands[HAND_SET_BYTES]; // of a team without a profile. The others are in ultimate_team.h
} CardTeam;

extern CardTeam cardTeams[TEAMS_PER_GAME];

// The places of the pictures while the packs are opened
#define CARD_PLACE(team, card) ((team) * TEAM_CARDS + (card))

int cardBox_getCharacter(int number); // CHAR_ID
int cardBox_getFirst(int character); // the number of its first card. The others follow
int cardBox_getCopies(int number); // how many cards the box has of the same character
int cardBox_findNewNumber(int oldNumber); // of a card from version 1.0.0, which had 90
FIELDING_POSITION cardBox_getPosition(int number); // that the better kinds of the card are made for

void cardBox_setKept(BOOL isKept); // whether the packs are for Ultimate Team or a season, where good cards are rarer
void cardBox_fill(void); // puts all cards back in the box
BOOL cardBox_hasTeam(void); // whether it has enough cards for all packs of a team

// Shuffles the box and takes a pack out of it, with its best card last. Shuffling only now makes it depend on when the
// players pressed their buttons, as the menus' random numbers start out much the same each time.
void cardBox_openPack(Card* cards);

// The same with a card for sure that is rated TOP_CARD_RATING or higher
#define TOP_CARD_RATING 88
void cardBox_openTopPack(Card* cards);

// One in how many packs has this very card in this kind, out of a full box. Large numbers are rounded.
int cardBox_getOdds(const Card* card);

// What the kind of a card does to the own stats of its character. The cards of a character each have their own way.
void cardBox_readBoost(const StatTable* stats, const Card* card, CardBoost* read);
void cardBox_addBoost(StatTable* stats, const Card* card);

// The overall rating of a card. In every kind, the characters are in the order of the community's tier list.
int cardBox_rate(const Card* card);

// From the start of a match until the players are back in the menus. Copies of a character are allowed for that long.
void cardBox_startGame(void);
void cardBox_startUltimateGame(void); // with the cards that the profiles have for good
void cardBox_stopGame(void);
BOOL cardBox_isPlaying(void);

// The card of a player of the match, by the place in inMemRoster. NULL if the match has no cards.
void cardBox_setPlayer(int team, int player, const Card* card);
const Card* cardBox_getPlayer(int team, int player);
BOOL cardBox_isUltimate(void);

#endif // !__MODS_CARD_BOX_H_
