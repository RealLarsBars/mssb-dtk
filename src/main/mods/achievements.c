#include "main/mods/achievements.h"

const char* const achievementNames[ACHIEVEMENT_COUNT] = {
    "First Win",     "No-Hitter",      "Perfect Game",  "Shutout",       "The Cycle",        "Grand Slam",
    "Walk-Off",      "Comeback",       "Triple Threat", "Moonshot",      "Strikeout King",   "Base Burglar",
    "Clean Game",    "Run Machine",    "Hundred Homers", "Top of the List",
};

const char* const achievementHelp[ACHIEVEMENT_COUNT] = {
    "Win a game.",
    "Win a game of 5 or more innings without allowing a hit.",
    "Win a game of 5 or more innings without letting anyone\nreach base.",
    "Win a game of 5 or more innings without allowing a run.",
    "Hit a single, a double, a triple and a home run in one\ngame with the same character.",
    "Hit a home run with the bases loaded.",
    "Win a game with the last play, in the bottom of the\nlast inning.",
    "Win a game after being behind by 4 or more runs at the\nend of an inning.",
    "Hit 3 home runs in one game with the same character.",
    "Hit a home run of 450 feet or more.",
    "Strike out 10 batters in one game with the same pitcher.",
    "Steal 5 bases in one game as a team.",
    "Win a game of 5 or more innings without an error.",
    "Score 15 runs in one game.",
    "Hit 100 home runs with this profile, in all games together.",
    "Win at least one game against every other profile.",
};

BOOL achievements_has(int profile, ACHIEVEMENT achievement) {
    return profiles[profile].achievements >> achievement & 1;
}

int achievements_count(int profile) {
    int count = 0;
    int i;

    for (i = 0; i < ACHIEVEMENT_COUNT; i++) {
        count += achievements_has(profile, (ACHIEVEMENT)i);
    }
    return count;
}
