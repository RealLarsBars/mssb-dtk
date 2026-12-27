#ifndef __MODS_SERIES_H_
#define __MODS_SERIES_H_

#include "mssbTypes.h"

// A best-of series of Exhibition games between the same teams (MOD_SERIES). It lasts until somebody has won it, or
// until the players go back to the main menu.

// Called when a match loads. Starts a new series, unless the last game asked to go on with one.
void series_startGame(void);

// Called when a game is over. `winner` is a team of the roster; anything else is a tie, which doesn't count.
void series_endGame(int winner);

// Goes on with a series that was broken off. Called before the match loads.
void series_resume(int length, int wins0, int wins1);

// The teams take turns batting first.
void series_goOn(void);

BOOL series_isOn(void);

// How many games it can take, and how many wins it needs.
int series_getLength(void);
int series_getWinsNeeded(void);

int series_getWins(int team);

// -1: nobody has won it yet.
int series_getWinner(void);

#endif // !__MODS_SERIES_H_
