#include "menus/mods_menu/card_club.h"
#include "main/mods/card_draw.h"
#include "menus/mods_menu/season.h"
#include "main/mods/ultimate_team.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/tournament_menu.h"
#include "string.h"

#define KIND_BITS 3
#define KIND_MASK ((1 << KIND_BITS) - 1)

static BOOL isSeason;
static int packTeam = TOURNAMENT_NOBODY; // without a game

void cardClub_setSeason(BOOL isIt) {
    isSeason = isIt;
}

BOOL cardClub_isSeason(void) {
    return isSeason;
}

void cardClub_setSeasonTeam(int seasonTeam) {
    packTeam = seasonTeam;
}

int cardClub_getSeasonTeam(int team) {
    return packTeam != TOURNAMENT_NOBODY ? packTeam : season_getMatchTeam(team);
}

// ---- The season's cards ----

static SeasonTeam* getSeasonTeam(int team) {
    return &season.teams[cardClub_getSeasonTeam(team)];
}

static int countSeasonCards(const SeasonTeam* team) {
    return team->packs * SEASON_PACK_CARDS;
}

static void readCard(const SeasonTeam* team, int index, Card* card) {
    const SeasonPack* pack = &team->u.cards.packs[index / SEASON_PACK_CARDS];
    int kinds = pack->kinds[0] << 8 | pack->kinds[1];

    card->number = pack->numbers[index % SEASON_PACK_CARDS];
    card->kind = kinds >> KIND_BITS * (index % SEASON_PACK_CARDS) & KIND_MASK;
}

static void writeCard(SeasonTeam* team, int index, const Card* card) {
    SeasonPack* pack = &team->u.cards.packs[index / SEASON_PACK_CARDS];
    int shift = KIND_BITS * (index % SEASON_PACK_CARDS);
    int kinds = pack->kinds[0] << 8 | pack->kinds[1];

    kinds = (kinds & ~(KIND_MASK << shift)) | card->kind << shift;
    pack->numbers[index % SEASON_PACK_CARDS] = card->number;
    pack->kinds[0] = kinds >> 8;
    pack->kinds[1] = kinds;
}

static BOOL isOnSeasonTeam(const SeasonTeam* team, int index) {
    int i;

    for (i = 0; i < SEASON_TEAM_CARDS && team->u.cards.hasTeam; i++) {
        if (team->u.cards.players[i] == index) {
            return TRUE;
        }
    }
    return FALSE;
}

// Where a new card goes when the team has no more room, or NO_CARD if all cards there are better
static int findWeakest(const SeasonTeam* team, const Card* card) {
    int lowest = cardBox_rate(card);
    int found = NO_CARD;
    int i;

    for (i = 0; i < countSeasonCards(team); i++) {
        Card other;

        readCard(team, i, &other);
        if (!isOnSeasonTeam(team, i) && cardBox_rate(&other) < lowest) {
            lowest = cardBox_rate(&other);
            found = i;
        }
    }
    return found;
}

static void openSeasonPack(SeasonTeam* team, Card* cards) {
    BOOL hasRoom = team->packs < SEASON_MOST_PACKS;
    int i;

    cardBox_fill();
    cardBox_openPack(cards);
    for (i = 0; i < SEASON_PACK_CARDS; i++) {
        int index = hasRoom ? countSeasonCards(team) + i : findWeakest(team, &cards[i]);

        if (index != NO_CARD) {
            writeCard(team, index, &cards[i]);
        }
    }
    if (hasRoom) {
        team->packs++;
    }
    team->newPacks--;
    season_keep();
}

static void loadSeasonTeam(const SeasonCards* saved, const SeasonTeam* from, CardTeam* team) {
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        readCard(from, saved->players[i], &team->cards[i]);
        team->spots[i] = i;
        if (from->otherHands[i / 8] >> i % 8 & 1) {
            cardSet_add(team->otherHands, team->cards[i].number, CARD_NORMAL);
        }
    }
    memcpy(team->order, saved->order, sizeof(team->order));
    team->count = TEAM_CARDS;
    team->isOrdered = TRUE;
}

// The place of a card among all of the team's, but not of a copy that `players` have already
static int findCard(const SeasonTeam* team, const Card* card, const u8* players, int count) {
    int i;
    int k;

    for (i = 0; i < countSeasonCards(team); i++) {
        Card other;

        readCard(team, i, &other);
        if (other.number != card->number || other.kind != card->kind) {
            continue;
        }
        for (k = 0; k < count && players[k] != i; k++) {}
        if (k == count) {
            return i;
        }
    }
    return 0;
}

static void keepSeasonTeam(SeasonTeam* to, const CardTeam* team) {
    SeasonCards* saved = &to->u.cards;
    int i;
    int k;

    memset(to->otherHands, 0, sizeof(to->otherHands));
    for (i = 0; i < TEAM_CARDS; i++) {
        to->otherHands[i / 8] |= cardTeamMenu_hasOtherHand(team, team->spots[i]) << i % 8;
        saved->players[i] = findCard(to, &team->cards[team->spots[i]], saved->players, i);
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            if (team->order[k] == team->spots[i]) {
                saved->order[k] = i;
            }
        }
    }
    saved->hasTeam = TRUE;
    season_keep();
}

int cardClub_countSeasonCards(int seasonTeam) {
    return countSeasonCards(&season.teams[seasonTeam]);
}

void cardClub_readSeasonCard(int seasonTeam, int index, Card* card) {
    readCard(&season.teams[seasonTeam], index, card);
}

// A copy that isn't on the team goes first.
static int findTradedCard(const SeasonTeam* team, const Card* card) {
    int found = 0;
    int i;

    for (i = 0; i < countSeasonCards(team); i++) {
        Card other;

        readCard(team, i, &other);
        if (other.number == card->number && other.kind == card->kind) {
            found = i;
            if (!isOnSeasonTeam(team, i)) {
                break;
            }
        }
    }
    return found;
}

void cardClub_swapSeasonCards(int team0, const Card* card0, int team1, const Card* card1) {
    int index0 = findTradedCard(&season.teams[team0], card0);
    int index1 = findTradedCard(&season.teams[team1], card1);

    writeCard(&season.teams[team0], index0, card1);
    writeCard(&season.teams[team1], index1, card0);
}

// ---- Either ----

BOOL cardClub_exists(int team) {
    return isSeason ? cardTeams[team].isHuman : cardTeams[team].profile != PROFILE_NONE;
}

void cardClub_start(int team) {
    if (!isSeason) {
        ultimateTeam_start(cardTeams[team].profile);
    }
}

int cardClub_getCopies(int team, int number, CARD_KIND kind) {
    const SeasonTeam* from;
    int count = 0;
    int i;

    if (!isSeason) {
        return ultimateTeam_getCopies(cardTeams[team].profile, number, kind);
    }
    from = getSeasonTeam(team);
    for (i = 0; i < countSeasonCards(from); i++) {
        Card card;

        readCard(from, i, &card);
        count += card.number == number && card.kind == kind;
    }
    return count;
}

int cardClub_countForTeam(int team) {
    return isSeason ? countSeasonCards(getSeasonTeam(team)) : ultimateTeam_countForTeam(cardTeams[team].profile);
}

int cardClub_getPacks(int team) {
    return isSeason ? getSeasonTeam(team)->newPacks : ultimateTeam_getPacks(cardTeams[team].profile);
}

void cardClub_openPack(int team, Card* cards, u16* dust) {
    if (isSeason) {
        openSeasonPack(getSeasonTeam(team), cards);
        memset(dust, 0, PACK_SIZE * sizeof(*dust));
    } else {
        ultimateTeam_openPack(cardTeams[team].profile, cards, dust);
    }
}

BOOL cardClub_loadTeam(int team) {
    const SeasonTeam* from;

    if (!isSeason) {
        return ultimateTeam_loadTeam(cardTeams[team].profile, &cardTeams[team]);
    }
    from = getSeasonTeam(team);
    if (!from->u.cards.hasTeam) {
        return FALSE;
    }
    loadSeasonTeam(&from->u.cards, from, &cardTeams[team]);
    return TRUE;
}

void cardClub_keepTeam(int team) {
    if (isSeason) {
        keepSeasonTeam(getSeasonTeam(team), &cardTeams[team]);
    } else {
        ultimateTeam_keepTeam(cardTeams[team].profile, &cardTeams[team]);
    }
}

void cardClub_prepareCpuTeam(int team) {
    SeasonTeam* from = getSeasonTeam(team);
    Card cards[PACK_SIZE];

    while (from->newPacks > 0) {
        openSeasonPack(from, cards);
    }
    cardTeamMenu_pickBestOfClub(&cardTeams[team]);
    cardClub_keepTeam(team);
}
