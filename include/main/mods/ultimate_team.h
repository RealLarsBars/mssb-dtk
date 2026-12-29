#ifndef __MODS_ULTIMATE_TEAM_H_
#define __MODS_ULTIMATE_TEAM_H_

#include "main/mods/card_box.h"

// Ultimate Team: each profile has cards of its own for good, and a team made of them. A game between two people earns
// both a pack. A card that the profile has already, in the same kind, turns into dust, which buys packs and makes cards better. In the save
// file. The screens are in menus/mods_menu/card_club_menu.h.

#define ULTIMATE_PACK_PRICE 200 // in dust

// Gives a profile its first packs, and a pack if it hasn't enough cards for a team and no way to get more.
void ultimateTeam_start(int profile);

// Every kind of a card is one of its own, so a profile can have all five of the same number.
BOOL ultimateTeam_has(int profile, int number, CARD_KIND kind);
int ultimateTeam_getBestKind(int profile, int number); // or NO_CARD without any
int ultimateTeam_count(int profile, CARD_KIND kind);
int ultimateTeam_countAll(int profile);     // of ALL_CARDS
int ultimateTeam_countForTeam(int profile); // the different numbers, as a team can only have one kind of each
int ultimateTeam_getDust(int profile);
int ultimateTeam_getPacks(int profile); // that wait to be opened

BOOL ultimateTeam_buyPack(int profile); // FALSE: not enough dust

// Opens a waiting pack from a full box and keeps its cards. `dust` is what each card turned into, or 0 for one that is kept.
void ultimateTeam_openPack(int profile, Card* cards, u16* dust);

// An upgrade adds the next kind of a card. The card itself stays.
int ultimateTeam_getUpgradePrice(int profile, int number, CARD_KIND kind); // 0: the profile has the next one, or there is none
BOOL ultimateTeam_upgrade(int profile, int number, CARD_KIND kind);        // FALSE: not enough dust

// The team as the profile left it, without the pictures. FALSE: there is none yet.
BOOL ultimateTeam_loadTeam(int profile, CardTeam* team);
void ultimateTeam_keepTeam(int profile, const CardTeam* team);

// Once the players of a match are in their places. It remembers which card each of them is.
void ultimateTeam_startGame(void);
const Card* ultimateTeam_getPlayer(int team, int player);

// After a match. Both players get a pack if it was an Ultimate Team game between people.
void ultimateTeam_endGame(void);
BOOL ultimateTeam_takeReward(void); // TRUE once after such a game, for the menus to open the packs

void ultimateTeam_erase(int profile);

// `padding` is the one of the SaveImage. A change is saved along with the profiles.
void ultimateTeam_store(u8* padding);
void ultimateTeam_load(u8* padding);

#endif // !__MODS_ULTIMATE_TEAM_H_
