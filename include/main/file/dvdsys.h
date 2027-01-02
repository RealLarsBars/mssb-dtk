#ifndef __FILE_DVDSYS_H_
#define __FILE_DVDSYS_H_

#include "mssbTypes.h"

void manageFileReadingProcess(void);

void* ARAMTransfer(void* file, s32 destination, s32 mode, s32 aram);

void dvdsys_finishLoad(void); // only with ONLINE_TEST

#endif // !__FILE_DVDSYS_H_
