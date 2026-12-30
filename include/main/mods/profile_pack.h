#ifndef __MODS_PROFILE_PACK_H_
#define __MODS_PROFILE_PACK_H_

#include "main/mods/profiles.h"

// A profile with its Ultimate Team, as it is on the memory card (save_store.h). Every number takes only the bits it
// needs, and characters and cards that never played take 1 bit. Nothing is lost.

#define PROFILE_PACK_BYTES 0x4000 // the most that one can take

// `bytes` are those of the memory card. Returns how many it takes, or 0 if it doesn't fit in `size`.
int profilePack_write(int profile, u8* bytes, int size);

// FALSE: the bytes aren't a whole profile. Then its place is empty.
BOOL profilePack_read(int profile, const u8* bytes, int size);

// Those of another card: only the profile, without its Ultimate Team. A write takes that from `old`, which can be
// empty.
BOOL profilePack_readCareer(Profile* career, const u8* bytes, int size);
int profilePack_writeCareer(const Profile* career, const u8* old, int oldSize, u8* bytes, int size);

#endif // !__MODS_PROFILE_PACK_H_
