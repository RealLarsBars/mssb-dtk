#ifndef __MODS_CARD_BOX_H_
#define __MODS_CARD_BOX_H_

#include "main/mods/profiles.h"
#include "game/character_stats.h"

// The box of the card packs game: 90 cards that both teams pull from, so a card that somebody has is gone for the other.
// Each team opens packs and plays with nine of its cards. The screens are in menus/mods_menu/card_packs_menu.h.

#define CARD_COUNT 90
#define PACK_SIZE 5
#define PACKS_PER_TEAM 3
#define TEAM_CARDS (PACK_SIZE * PACKS_PER_TEAM)

// How many bases the mark of the card has.
typedef enum _CARD_RARITY {
    CARD_SINGLE = 1,
    CARD_DOUBLE,
    CARD_TRIPLE,
    CARD_HOME_RUN,
    CARD_GRAND_SLAM, // only Bowser. Its mark is that of a home run
} CARD_RARITY;

typedef struct Card {
    u8 number; // of the 90, in the order of tools/mods/cards/card_pictures.py
    u8 isFoil;
} Card;

#define NO_CARD (-1)

// A team in a game with card packs. It stays until the end of a series, for the next game's lineup.
typedef struct CardTeam {
    char name[PROFILE_NAME_LENGTH + 1];
    u8 isHuman;
    u8 hasSwapped; // a pack for another one, which each team can do once
    u8 count;      // of its cards
    s8 profile;    // or PROFILE_NONE
    Card cards[TEAM_CARDS];
    u8 places[TEAM_CARDS];     // where menus/mods_menu/card_pictures.h has them
    s8 spots[TEAM_CARDS];      // the card at each FIELDING_POSITION, then those on the bench. NO_CARD until they are picked
    s8 order[PLAYERS_PER_TEAM]; // the cards of the nine as they bat
} CardTeam;

extern CardTeam cardTeams[TEAMS_PER_GAME];

// The places of the pictures while the packs are opened
#define CARD_PLACE(team, card) ((team) * TEAM_CARDS + (card))

int cardBox_getCharacter(int number); // CHAR_ID
CARD_RARITY cardBox_getRarity(int number);
int cardBox_getCopies(int number); // how many cards the box has of the same character

void cardBox_fill(void); // puts all cards back in the box
BOOL cardBox_hasTeam(void); // whether it has enough cards for all packs of a team

// Shuffles the box and takes a pack out of it, with its best card last. Shuffling only now makes it depend on when the
// players pressed their buttons, as the menus' random numbers start out much the same each time.
void cardBox_openPack(Card* cards);

void cardBox_returnPack(const Card* cards); // puts the pack that was opened last back in the box

// What a foil card adds to its player's stats.
void cardBox_addFoil(StatTable* stats);

// From the start of a match until the players are back in the menus. Copies of a character are allowed for that long.
void cardBox_startGame(void);
void cardBox_stopGame(void);
BOOL cardBox_isPlaying(void);

#endif // !__MODS_CARD_BOX_H_
