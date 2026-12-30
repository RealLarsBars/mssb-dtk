#ifndef __MODS_ARAM_COPY_H_
#define __MODS_ARAM_COPY_H_

#include "mssbTypes.h"

// Copies to and from the audio memory, and waits until it is done. All addresses and sizes are multiples of 32.
void aramCopy_put(u32 aram, const void* from, u32 size);
void aramCopy_take(void* to, u32 aram, u32 size);

#endif // !__MODS_ARAM_COPY_H_
