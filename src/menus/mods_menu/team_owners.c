#include "menus/mods_menu/team_owners.h"
#include "main/mods/profiles.h"

// The choices in their order: the profiles, a guest, and the CPU's levels
#define GUEST PROFILE_COUNT
#define CHOICE_COUNT (GUEST + TOURNAMENT_PLAYER_COUNT)

static int getChoice(const TeamOwner* owner) {
    if (owner->player != TOURNAMENT_PLAYER_HUMAN) {
        return GUEST + owner->player;
    }
    return owner->profile != 0 ? owner->profile - 1 : GUEST;
}

static void setChoice(TeamOwner* owner, int choice) {
    owner->player = choice < GUEST ? TOURNAMENT_PLAYER_HUMAN : choice - GUEST;
    owner->profile = choice < GUEST ? choice + 1 : 0;
}

static BOOL isTaken(const TeamOwner* owners, int count, int team, int profile) {
    int i;

    for (i = 0; i < count; i++) {
        if (i != team && owners[i].profile == profile + 1) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL isPossible(const TeamOwner* owners, int count, int team, int choice) {
    return choice >= GUEST || (profiles_isMade(choice) && !isTaken(owners, count, team, choice));
}

void teamOwners_init(TeamOwner* owners, int count) {
    int filled = 0;
    int i;

    for (i = 0; i < count; i++) {
        setChoice(&owners[i], GUEST + TOURNAMENT_PLAYER_CPU_NORMAL);
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS && filled < count; i++) {
        if (profiles_getPicked(i) != PROFILE_NONE) {
            setChoice(&owners[filled++], profiles_getPicked(i));
        }
    }
    for (i = 0; i < PROFILE_COUNT && filled < count; i++) {
        if (isPossible(owners, count, filled, i)) {
            setChoice(&owners[filled++], i);
        }
    }
    if (filled == 0) {
        setChoice(&owners[0], GUEST);
    }
}

void teamOwners_change(TeamOwner* owners, int count, int team, int direction) {
    int choice = getChoice(&owners[team]);

    do {
        choice = (choice + CHOICE_COUNT + direction) % CHOICE_COUNT;
    } while (!isPossible(owners, count, team, choice));
    setChoice(&owners[team], choice);
}

int teamOwners_countPeople(const TeamOwner* owners, int count) {
    int people = 0;
    int i;

    for (i = 0; i < count; i++) {
        people += owners[i].player == TOURNAMENT_PLAYER_HUMAN;
    }
    return people;
}

const char* teamOwners_getName(const TeamOwner* owners, int team) {
    static const char* const names[TOURNAMENT_PLAYER_COUNT] = { "GUEST", "CPU WEAK", "CPU NORMAL", "CPU STRONG" };

    return owners[team].profile != 0 ? profiles_getName(owners[team].profile - 1) : names[owners[team].player];
}

void teamOwners_pickProfiles(const TeamOwner* first, const TeamOwner* second) {
    profiles_pick(0, first->profile - 1);
    if (second->player == TOURNAMENT_PLAYER_HUMAN) {
        profiles_pick(1, second->profile - 1);
    }
}
