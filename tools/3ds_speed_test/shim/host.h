// What the game's side asks of the program around it: host_linux.c in a test on a PC, the app's veneers on the 3DS.
#ifndef SPEED_TEST_HOST_H
#define SPEED_TEST_HOST_H

enum { HOST_FILE_OWN, HOST_FILE_GAME, HOST_FILE_OWN_LIST }; // aaaa.dat, ZZZZ.dat and the list of the first one's files

void host_print(const char* text);
void host_stop(const char* text); // doesn't return
int host_read(int file, unsigned offset, unsigned size, void* to); // TRUE if all of it was read
unsigned* host_split(unsigned count); // lets the chip begin with these words of the picture. Where the next ones go, or NULL: as before

// The game's side of it, in main.c
#define GAME_HEAP_BYTES (22 * 1024 * 1024)
void game_boot(void);
void game_update(void);
void game_draw(int isForShadows);
int game_isMatchRunning(void);
extern int filesRead, bytesRead; // since the start

#endif
