#include "menus/mods_menu/placement_rewards.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"

// A tournament has packs for the first four.
#define TOURNAMENT_FEWEST_PACKS 2 // for the champion
#define TOURNAMENT_GAMES_PER_PACK 3
#define TOURNAMENT_DUST_PER_GAME 20

// A season takes longer, so it has more of everything, and packs for everybody.
#define SEASON_FEWEST_PACKS 3
#define SEASON_GAMES_PER_PACK 2
#define SEASON_MOST_PACKS 20
#define SEASON_MOST_PACKS_PER_GAME 2 // so that a season of a game or two isn't the quickest way to packs
#define SEASON_DUST_PER_GAME 40
#define SEASON_GAMES_FOR_TOP_PACK 5

static int countTournamentPacks(int games, int place) {
    int packs = TOURNAMENT_FEWEST_PACKS + games / TOURNAMENT_GAMES_PER_PACK;

    return place == 0 ? packs : place == 1 ? packs / 2 : place < 4 ? packs / 4 : 0;
}

static int countSeasonPacks(int games, int place) {
    int most = MIN(SEASON_MOST_PACKS, games * SEASON_MOST_PACKS_PER_GAME);
    int packs = MIN(SEASON_FEWEST_PACKS + games / SEASON_GAMES_PER_PACK, most);

    if (place == 0 || packs == 0) {
        return packs;
    }
    packs = place == 1 ? packs * 2 / 3 : place < 4 ? packs / 2 : packs / 3;
    return packs > 0 ? packs : 1;
}

static int countPacks(BOOL isSeason, int games, const Placement* placement) {
    return (isSeason ? countSeasonPacks(games, placement->place) : countTournamentPacks(games, placement->place)) + placement->bonus;
}

static int getDust(BOOL isSeason, int games) {
    return games * (isSeason ? SEASON_DUST_PER_GAME : TOURNAMENT_DUST_PER_GAME);
}

BOOL placementRewards_arePossible(const Placement* placements, int count) {
    int people = 0;
    int i;

    for (i = 0; i < count; i++) {
        people += placements[i].owner != 0;
    }
    return people >= 2;
}

BOOL placementRewards_hasTopPack(int games) {
    return games >= SEASON_GAMES_FOR_TOP_PACK;
}

void placementRewards_give(const Placement* placements, int count, BOOL isSeason, int games) {
    int i;

    if (!placementRewards_arePossible(placements, count)) {
        return;
    }
    for (i = 0; i < count; i++) {
        int profile = placements[i].owner - 1;

        if (profile >= 0 && profiles_isMade(profile)) {
            ultimateTeam_give(profile, countPacks(isSeason, games, &placements[i]), getDust(isSeason, games));
            if (isSeason && placementRewards_hasTopPack(games)) {
                ultimateTeam_giveTopPack(profile);
            }
        }
    }
}

void placementRewards_write(BOOL isSeason, int games, const Placement* placement, char* text) {
    int packs = countPacks(isSeason, games, placement);

    if (packs != 0) {
        text = menuFrame_append(menuFrame_writeNumber(text, packs), packs == 1 ? " pack, " : " packs, ");
    }
    menuFrame_append(menuFrame_writeNumber(text, getDust(isSeason, games)), " dust");
}
