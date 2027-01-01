| The Palm OS calls of the module, as C functions (built with -mshort).
        .macro trapfn name, num, words
        .section .text.\name,"ax"
        .globl \name
\name:
        link.w %fp,#-4
        move.l %d2,-4(%fp)
        .set off, 6 + 2 * \words
        .rept \words
        move.w off(%fp),-(%sp)
        .set off, off - 2
        .endr
        trap #15
        .word \num
        move.l -4(%fp),%d2
        unlk %fp
        rts
        .endm

        trapfn MemPtrNew, 0xA013, 2
        trapfn MemPtrFree, 0xA012, 2
        trapfn MemPtrSize, 0xA016, 2
        trapfn MemSet, 0xA027, 5
        trapfn MemMove, 0xA026, 6
        trapfn MemHandleLock, 0xA021, 2
        trapfn MemHandleUnlock, 0xA022, 2
        trapfn MemHandleSize, 0xA02D, 2
        trapfn DmGet1Resource, 0xA060, 3
        trapfn DmNewResource, 0xA06C, 7
        trapfn DmReleaseResource, 0xA061, 2
        trapfn DmWrite, 0xA076, 8
        trapfn DmCreateDatabase, 0xA041, 8
        trapfn DmDeleteDatabase, 0xA042, 3
        trapfn DmFindDatabase, 0xA045, 3
        trapfn DmOpenDatabase, 0xA049, 4
        trapfn DmCloseDatabase, 0xA04A, 2
        trapfn DmNumRecords, 0xA04F, 2
        trapfn DmQueryRecord, 0xA05B, 3
        trapfn DmGetRecord, 0xA05C, 3
        trapfn DmReleaseRecord, 0xA05E, 4
        trapfn DmGetNextDatabaseByTypeCreator, 0xA078, 12
        trapfn SysAppStartup, 0xA08F, 6
        trapfn SysAppExit, 0xA090, 6
        trapfn SysHandleEvent, 0xA0A9, 2
        trapfn EvtGetEvent, 0xA11D, 4
        trapfn WinDrawChars, 0xA220, 5
        trapfn StrLen, 0xA0C7, 2
        trapfn DmNewRecord, 0xA055, 6
        trapfn DmDatabaseInfo, 0xA046, 25
        trapfn DmSetDatabaseInfo, 0xA047, 25
