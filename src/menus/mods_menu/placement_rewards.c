#include "menus/mods_menu/placement_rewards.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"

#define FEWEST_PACKS 2 // for the champion
#define GAMES_PER_PACK 3
#define MOST_PACKS 12
#define DUST_PER_GAME 20

static int countPacks(int games, const Placement* placement) {
    int packs = FEWEST_PACKS + games / GAMES_PER_PACK;

    if (packs > MOST_PACKS) {
        packs = MOST_PACKS;
    }
    switch (placement->place) {
        case 0:
            break;
        case 1:
            packs /= 2;
            break;
        case 2:
        case 3:
            packs /= 4;
            break;
        default:
            packs = 0;
            break;
    }
    return packs + placement->bonus;
}

static int getDust(int games) {
    return games * DUST_PER_GAME;
}

BOOL placementRewards_arePossible(const Placement* placements, int count) {
    int people = 0;
    int i;

    for (i = 0; i < count; i++) {
        people += placements[i].owner != 0;
    }
    return people >= 2;
}

void placementRewards_give(const Placement* placements, int count, int games) {
    int i;

    if (!placementRewards_arePossible(placements, count)) {
        return;
    }
    for (i = 0; i < count; i++) {
        int profile = placements[i].owner - 1;

        if (profile >= 0 && profiles_isMade(profile)) {
            ultimateTeam_give(profile, countPacks(games, &placements[i]), getDust(games));
        }
    }
}

void placementRewards_write(int games, const Placement* placement, char* text) {
    int packs = countPacks(games, placement);

    if (packs != 0) {
        text = menuFrame_append(menuFrame_writeNumber(text, packs), packs == 1 ? " pack, " : " packs, ");
    }
    menuFrame_append(menuFrame_writeNumber(text, getDust(games)), " dust");
}
