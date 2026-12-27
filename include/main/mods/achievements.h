#ifndef __MODS_ACHIEVEMENTS_H_
#define __MODS_ACHIEVEMENTS_H_

#include "main/mods/profiles.h"

// What a profile can achieve in finished games. The order is the one of the bits in Profile.achievements, so new ones go
// at the end.
typedef enum _ACHIEVEMENT {
    ACHIEVEMENT_WIN,
    ACHIEVEMENT_NO_HITTER,
    ACHIEVEMENT_PERFECT_GAME,
    ACHIEVEMENT_SHUTOUT,
    ACHIEVEMENT_CYCLE,
    ACHIEVEMENT_GRAND_SLAM,
    ACHIEVEMENT_WALK_OFF,
    ACHIEVEMENT_COMEBACK,
    ACHIEVEMENT_THREE_HOMERS,
    ACHIEVEMENT_MOONSHOT,
    ACHIEVEMENT_STRIKEOUTS,
    ACHIEVEMENT_STEALS,
    ACHIEVEMENT_NO_ERRORS,
    ACHIEVEMENT_RUNS,
    ACHIEVEMENT_HUNDRED_HOMERS,
    ACHIEVEMENT_BEAT_EVERYONE,
    ACHIEVEMENT_COUNT,
} ACHIEVEMENT;

// What the ones with a number ask for. achievements.c says the same in words.
#define ACHIEVEMENT_FULL_GAME_INNINGS 5
#define ACHIEVEMENT_COMEBACK_RUNS 4
#define ACHIEVEMENT_HOMERS_IN_GAME 3
#define ACHIEVEMENT_MOONSHOT_FEET 450
#define ACHIEVEMENT_STRIKEOUTS_IN_GAME 10
#define ACHIEVEMENT_STEALS_IN_GAME 5
#define ACHIEVEMENT_RUNS_IN_GAME 15
#define ACHIEVEMENT_LIFETIME_HOMERS 100

extern const char* const achievementNames[ACHIEVEMENT_COUNT];
extern const char* const achievementHelp[ACHIEVEMENT_COUNT];

BOOL achievements_has(int profile, ACHIEVEMENT achievement);
int achievements_count(int profile);

#endif // !__MODS_ACHIEVEMENTS_H_
