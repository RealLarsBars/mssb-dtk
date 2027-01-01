#ifndef __MODS_ULTIMATE_TEAM_H_
#define __MODS_ULTIMATE_TEAM_H_

#include "main/mods/card_box.h"

// Ultimate Team: each profile has cards of its own for good, and a team made of them. A game between two people earns
// both a pack, or dust if it is short. Copies that the profile doesn't need can be turned into dust, which buys packs and
// makes cards better. It is saved with the profile. The screens are in menus/mods_menu/card_club_menu.h.

#define ULTIMATE_PACK_PRICE 200 // in dust
#define MOST_COPIES 7 // of a card in the same kind. Any more turn into dust

// Gives a profile its first packs, and a pack if it hasn't enough cards for a team and no way to get more.
void ultimateTeam_start(int profile);

// Every kind of a card is one of its own, so a profile can have all five of the same number.
BOOL ultimateTeam_has(int profile, int number, CARD_KIND kind);
int ultimateTeam_getCopies(int profile, int number, CARD_KIND kind);
int ultimateTeam_count(int profile, CARD_KIND kind);
int ultimateTeam_countAll(int profile);     // of ALL_CARDS
int ultimateTeam_countForTeam(int profile); // with all copies, as a team can have them too
int ultimateTeam_getDust(int profile);
int ultimateTeam_getPacks(int profile); // that wait to be opened, with the top packs
int ultimateTeam_getTopPacks(int profile); // those with a card of TOP_CARD_RATING or higher. They are opened first

BOOL ultimateTeam_buyPack(int profile); // FALSE: not enough dust

// Opens a waiting pack from a full box and keeps its cards. `dust` is what each card turned into, or 0 for one that is kept,
// as nearly all are.
void ultimateTeam_openPack(int profile, Card* cards, u16* dust);

// Turning a copy of a card into dust
int ultimateTeam_getCardDust(int number, CARD_KIND kind);
void ultimateTeam_giveUp(int profile, int number, CARD_KIND kind);

// The copies that are not on the team, apart from one if none is
int ultimateTeam_countSpares(int profile, int number, CARD_KIND kind);

// An upgrade adds the next kind of a card. The card itself stays.
int ultimateTeam_getUpgradePrice(int profile, int number, CARD_KIND kind); // 0: there is no next one, or no room for it
BOOL ultimateTeam_upgrade(int profile, int number, CARD_KIND kind);        // FALSE: not enough dust

// The team as the profile left it, without the pictures. FALSE: there is none yet.
BOOL ultimateTeam_loadTeam(int profile, CardTeam* team);
void ultimateTeam_keepTeam(int profile, const CardTeam* team);

// After any match between people, for all of their profiles. `innings` is how many the match was meant to have, or how many
// it had with extra innings. From 9 on, each profile gets a pack, and otherwise dust. The winners, home runs and shutouts
// get dust in any match. `earners` are the profiles of one team.
// Matches with the computer earn nothing: no `earners` and 0 innings. Neither do those without a whole inning.
void ultimateTeam_startMatch(void); // so that one that is quit doesn't show what the match before it earned
void ultimateTeam_endGame(const s8* earners, int count, int innings, int homeRuns, BOOL hasWon, BOOL isShutout);
void ultimateTeam_give(int profile, int packs, int dust); // for a place in a tournament or a season
void ultimateTeam_giveTopPack(int profile);
int ultimateTeam_getEarnedDust(int profile); // in the last match
BOOL ultimateTeam_isPackEarned(void); // whether it gave everybody a pack as well
BOOL ultimateTeam_takeNews(void); // TRUE once after a game of another mode that earned something
BOOL ultimateTeam_takeReward(void); // TRUE once after such a game, for the menus to open the packs

// Whether the player of a card bats with the other hand than usual, in all games with cards
BOOL ultimateTeam_hasOtherHand(int profile, int number);
void ultimateTeam_switchHand(int profile, int number);

void ultimateTeam_erase(int profile);

// What a profile has apart from its cards, for the save file
typedef struct ClubPlayer {
    u8 number; // as in Card
    u8 kind;
} ClubPlayer;

typedef struct ClubSave {
    u16 dust;
    u8 packs;
    u8 isStarted : 1;
    u8 hasTeam : 1;
    u8 topPacks : 6;
    s8 order[PLAYERS_PER_TEAM];     // places in `players`
    ClubPlayer players[TEAM_CARDS]; // in the order of CardTeam.spots
} ClubSave;

void ultimateTeam_getClub(int profile, ClubSave* club);
void ultimateTeam_setClub(int profile, const ClubSave* club);
void ultimateTeam_setCopies(int profile, int number, CARD_KIND kind, int count);

#endif // !__MODS_ULTIMATE_TEAM_H_
