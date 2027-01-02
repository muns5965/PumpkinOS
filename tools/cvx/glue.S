| Palm OS traps used by the runtime, as C functions (built with -mshort).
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
        trapfn TimGetSeconds, 0xA0F5, 0
        trapfn TimSecondsToDateTime, 0xA0FC, 4
        trapfn MemSet, 0xA027, 5
        trapfn MemMove, 0xA026, 6
        trapfn MemHandleLock, 0xA021, 2
        trapfn DmGet1Resource, 0xA060, 3
        trapfn SysHandleEvent, 0xA0A9, 2
        trapfn EvtGetEvent, 0xA11D, 4
        trapfn WinDrawChars, 0xA220, 5
        trapfn WinEraseRectangle, 0xA219, 3
        trapfn WinInvertRectangle, 0xA21A, 3
        trapfn WinDrawLine, 0xA213, 4
        trapfn WinInvertLine, 0xA216, 4
        trapfn WinSetForeColor, 0xA398, 1
        trapfn WinRGBToIndex, 0xA39E, 2
        trapfn FntCharsWidth, 0xA16B, 3
        trapfn FntCharHeight, 0xA167, 0
        trapfn FntWordWrap, 0xA2D9, 3
        trapfn StrLen, 0xA0C7, 2
        trapfn FrmNewForm, 0xA32B, 11
        trapfn FrmSetActiveForm, 0xA174, 2
        trapfn FrmDrawForm, 0xA171, 2
        trapfn FrmDeleteForm, 0xA170, 2
        trapfn SysAppStartup, 0xA08F, 6
        trapfn SysAppExit, 0xA090, 6
        trapfn WinDrawBitmap, 0xA226, 4
        trapfn FtrGet, 0xA27B, 5
        trapfn BmpCreate, 0xA3DD, 7
        trapfn BmpGetBits, 0xA376, 2
        trapfn BmpDelete, 0xA3DE, 2
        trapfn WinDrawRectangle, 0xA218, 3
        trapfn WinEraseLine, 0xA215, 4
        trapfn TimGetTicks, 0xA0F7, 0
        trapfn WinGetPixel, 0xA381, 2
        trapfn WinSaveBits, 0xA207, 4
        trapfn WinRestoreBits, 0xA208, 4
        trapfn SysTaskDelay, 0xA0A0, 2
        trapfn PrefGetAppPreferences, 0xA2D3, 8
        trapfn PrefSetAppPreferences, 0xA2D4, 8
        trapfn DmOpenDatabaseByTypeCreator, 0xA075, 5
        trapfn DmCloseDatabase, 0xA04A, 2
        trapfn DmNumRecords, 0xA04F, 2
        trapfn DmQueryRecord, 0xA05B, 3
        trapfn DmNewRecord, 0xA055, 6
        trapfn DmReleaseRecord, 0xA05E, 4
        trapfn DmWrite, 0xA076, 8
        trapfn MemHandleUnlock, 0xA022, 2
        trapfn DmCreateDatabase, 0xA041, 8
        trapfn DmFindDatabase, 0xA045, 3
        trapfn DmOpenDatabase, 0xA049, 5
        trapfn DmGetRecord, 0xA05C, 3
        trapfn DmResizeRecord, 0xA05D, 5
        trapfn DmRemoveRecord, 0xA056, 3
        trapfn MemHandleSize, 0xA02D, 2

| UInt16 WinSetCoordinateSystem(UInt16): a high density call, its number in d2
        .section .text.WinSetCoordinateSystem,"ax"
        .globl WinSetCoordinateSystem
WinSetCoordinateSystem:
        link.w %fp,#-4
        move.l %d2,-4(%fp)
        move.w 8(%fp),-(%sp)
        moveq #8,%d2
        trap #15
        .word 0xA3EC
        move.l -4(%fp),%d2
        unlk %fp
        rts

| Every CellVic system call of the application lands here. The stub did
| "jsr trampoline" followed by a word with (trap << 8 | number); the
| trampoline loaded the context into a1.
        .section .text.cvdisp,"ax"
        .globl cvdisp
cvdisp:
        move.l (%sp)+,%a0
        move.w (%a0),%d0
        pea 4(%sp)              | the application's arguments, 4 bytes each
        move.w %d0,-(%sp)
        move.l %a1,-(%sp)
        bsr.w cv_call
        lea 10(%sp),%sp
        rts
