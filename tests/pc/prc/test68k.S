| Small 68K Palm application for checking PumpkinOS without any third-party PRC.
| Build variants: default = text and events, -DSONYHR = calls a Sony HR trap.
	.macro	SYS num
	trap	#15
	.word	\num
	.endm
	.macro	TEXT label, len, y
	move.w	#\y, -(%sp)
	move.w	#8, -(%sp)
	move.w	#\len, -(%sp)
	pea	\label(%pc)
	SYS	0xA220			| WinDrawChars
	lea	10(%sp), %sp
	.endm
	.text
	.globl	start
start:
	link.w	%fp, #-48
	pea	-12(%fp)
	pea	-8(%fp)
	pea	-4(%fp)
	SYS	0xA08F			| SysAppStartup
	lea	12(%sp), %sp
	move.l	-4(%fp), %a0
	tst.w	(%a0)			| only sysAppLaunchCmdNormalLaunch
	bne	quit
	SYS	0xA206			| WinEraseWindow
	TEXT	msg1, 13, 20
	TEXT	han, 4, 40		| two CP949 syllables

	| TxtGetNextChar(han, 0, &ch): a CP949 aware system answers 2
	pea	-14(%fp)
	clr.l	-(%sp)
	pea	han(%pc)
	moveq	#6, %d2
	SYS	0xA2AB			| IntlDispatch
	lea	12(%sp), %sp
	add.b	#'0', %d0
	move.b	%d0, -16(%fp)
	TEXT	msg2, 11, 60
	move.w	#60, -(%sp)
	move.w	#80, -(%sp)
	move.w	#1, -(%sp)
	pea	-16(%fp)
	SYS	0xA220
	lea	10(%sp), %sp
#ifdef SONYHR
	pea	-18(%fp)
	pea	hrlib(%pc)
	SYS	0xA0BA			| SysLibFind
	addq.l	#8, %sp
	move.w	-18(%fp), -(%sp)
	SYS	0xA801			| HROpen
	addq.l	#2, %sp
	pea	-22(%fp)
	pea	-20(%fp)
	move.w	-18(%fp), -(%sp)
	SYS	0xA823			| HRWinGetWindowExtent
	lea	10(%sp), %sp
	TEXT	msg3, 10, 80
#endif
loop:
	move.l	#-1, -(%sp)
	pea	-48(%fp)
	SYS	0xA11D			| EvtGetEvent
	addq.l	#8, %sp
	cmp.w	#22, -48(%fp)		| appStopEvent
	beq	quit
	pea	-48(%fp)
	SYS	0xA0A9			| SysHandleEvent
	addq.l	#4, %sp
	bra	loop
quit:
	move.l	-12(%fp), -(%sp)
	move.l	-8(%fp), -(%sp)
	move.l	-4(%fp), -(%sp)
	SYS	0xA090			| SysAppExit
	lea	12(%sp), %sp
	moveq	#0, %d0
	unlk	%fp
	rts
msg1:	.ascii	"68K app is up"
	.even
msg2:	.ascii	"next char: "
	.even
msg3:	.ascii	"HR call OK"
	.even
han:	.byte	0xC7, 0xD1, 0xB1, 0xDB
	.even
hrlib:	.asciz	"Sony HR Library"
	.even
