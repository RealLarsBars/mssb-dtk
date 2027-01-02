// The console's functions that the test doesn't need: they only return. The graphics test has some of them.
    .syntax unified
    .arm
    .text
    .macro returns0 names:vararg
    .irp name, \names
    .weak \name
    .type \name, %function
\name:
    .endr
    mov r0, #0
    bx lr
    .endm

    returns0 AIInit, AIRegisterStreamCallback, AIResetStreamSampleCount, AISetStreamPlayState, AISetStreamTrigger
    returns0 AISetStreamVolLeft, AISetStreamVolRight, ARInit, ARQFlushQueue, ARQInit
    returns0 ARQRemoveOwnerRequest, ARQSetChunkSize, CARDCheck, CARDCheckAsync, CARDClose
    returns0 CARDCreate, CARDCreateAsync, CARDDelete, CARDDeleteAsync, CARDFormat
    returns0 CARDFormatAsync, CARDFreeBlocks, CARDGetResultCode, CARDGetSerialNo, CARDGetStatus
    returns0 CARDGetXferredBytes, CARDInit, CARDMount, CARDMountAsync, CARDOpen
    returns0 CARDProbeEx, CARDRead, CARDReadAsync, CARDSetAttributes, CARDSetAttributesAsync
    returns0 CARDSetStatus, CARDSetStatusAsync, CARDUnmount, CARDWriteAsync, DCFlushRange
    returns0 DCFlushRangeNoSync, DCInvalidateRange, DCStoreRange, DCStoreRangeNoSync, DVDCancel
    returns0 DVDCancelAsync, DVDCancelStreamAsync, DVDCheckDisk, DVDClose, DVDConvertPathToEntrynum
    returns0 DVDDumpWaitingQueue, DVDFastOpen, DVDGetCommandBlockStatus, DVDGetDriveStatus, DVDGetStreamErrorStatusAsync
    returns0 DVDGetStreamPlayAddrAsync, DVDInit, DVDOpen, DVDPrepareStreamAsync, DVDReadAsyncPrio
    returns0 DVDReadPrio, DVDStopStreamAtEndAsync
    returns0 GXAdjustForOverscan, GXBegin, GXCallDisplayList, GXClearGPMetric
    returns0 GXClearPixMetric, GXClearVCacheMetric, GXClearVtxDesc, GXCopyDisp, GXCopyTex
    returns0 GXDrawDone, GXFlush, GXInit, GXInitLightAttn
    returns0 GXInitLightColor, GXInitLightDir, GXInitLightPos, GXInitTexObjLOD, GXInitTlutObj
    returns0 GXInvalidateTexAll, GXInvalidateVtxCache, GXLoadLightObjImm, GXLoadNrmMtxImm, GXLoadPosMtxImm
    returns0 GXLoadTexMtxImm, GXLoadTexObj, GXLoadTlut, GXPixModeSync, GXReadDrawSync
    returns0 GXReadGP0Metric, GXReadGP1Metric, GXReadGPMetric, GXReadPixMetric, GXReadVCacheMetric
    returns0 GXSetAlphaCompare, GXSetAlphaUpdate, GXSetArray, GXSetBlendMode, GXSetChanAmbColor
    returns0 GXSetChanCtrl, GXSetChanMatColor, GXSetColorUpdate, GXSetCopyClear, GXSetCopyFilter
    returns0 GXSetCullMode, GXSetCurrentGXThread, GXSetCurrentMtx, GXSetDispCopyDst, GXSetDispCopyGamma
    returns0 GXSetDispCopySrc, GXSetDispCopyYScale, GXSetDrawSync, GXSetFog, GXSetGPMetric
    returns0 GXSetIndTexCoordScale, GXSetIndTexMtx, GXSetIndTexOrder, GXSetLineWidth, GXSetNumChans
    returns0 GXSetNumIndStages, GXSetNumTevStages, GXSetNumTexGens, GXSetPixelFmt, GXSetScissorBoxOffset
    returns0 GXSetTevAlphaIn, GXSetTevAlphaOp, GXSetTevColor, GXSetTevColorIn, GXSetTevColorOp
    returns0 GXSetTevDirect, GXSetTevIndWarp, GXSetTevKColor, GXSetTevKColorSel, GXSetTevOp
    returns0 GXSetTevOrder, GXSetTevSwapMode, GXSetTevSwapModeTable, GXSetTexCoordGen2, GXSetTexCoordScaleManually
    returns0 GXSetTexCopyDst, GXSetTexCopySrc, GXSetVCacheMetric, GXSetVtxAttrFmt, GXSetVtxDesc
    returns0 GXSetVtxDescv, GXSetZCompLoc, GXSetZMode, ICInvalidateRange, OSCancelThread
    returns0 OSCreateThread, OSDisableInterrupts, OSGetProgressiveMode, OSGetResetButtonState, OSGetResetCode
    returns0 OSGetSoundMode, OSInitSemaphore, OSInitThreadQueue, OSIsThreadSuspended, OSLink
    returns0 OSResetSystem, OSRestoreInterrupts, OSResumeThread, OSSetProgressiveMode, OSSetSoundMode
    returns0 OSSignalSemaphore, OSSleepThread, OSSuspendThread, OSUnlink, OSWaitSemaphore
    returns0 OSWakeupThread, PADClamp, PADControlMotor, PADInit, PADRecalibrate
    returns0 PADReset, PPCSync, SISetSamplingRate, VIConfigure, VIFlush
    returns0 VIGetDTVStatus, VIGetNextField, VIGetTvFormat, VIInit, VISetBlack
    returns0 VISetNextFrameBuffer, VISetPostRetraceCallback, VISetPreRetraceCallback, VIWaitForRetrace, movie_close
    returns0 movie_getStatus, movie_getWorkSize, movie_init, movie_isOpen, movie_isStopped
    returns0 movie_lastDecodeOk, movie_open, movie_pause, movie_play, movie_quit
    returns0 movie_setWorkBuffer, movie_stop, movie_update, sndAddEmitter, sndAddListener
    returns0 sndAuxCallbackChorus, sndAuxCallbackPrepareChorus, sndAuxCallbackPrepareReverbHI, sndAuxCallbackReverbHI, sndCheckEmitter
    returns0 sndFXCtrl, sndFXCtrl14, sndFXKeyOff, sndMasterVolume, sndOutputMode
    returns0 sndQuit, sndRemoveEmitter, sndRemoveListener, sndSeqGetValid, sndSeqLoop
    returns0 sndSeqStop, sndSeqVolume, sndSetAuxProcessingCallbacks, sndSetHooks, sndSilence
    returns0 sndStreamAllocEx, sndStreamFree, sndUpdateEmitter, sndUpdateListener, sndVolume
