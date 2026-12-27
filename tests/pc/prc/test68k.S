| Small 68K Palm application for checking PumpkinOS without any third-party PRC.
| Build variants: default = text and events, -DSONYHR = calls a Sony HR trap,
| -DHANGUL = CP949 text in each font and the Text Manager's answers.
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
#ifdef HANGUL
	.macro	FONT num
	move.w	#\num<<8, -(%sp)
	SYS	0xA164			| FntSetFont
	addq.l	#2, %sp
	.endm
	.macro	DIGIT x			| draws d0 (0-9) at x, y = 146
	add.b	#'0', %d0
	move.b	%d0, -16(%fp)
	move.w	#146, -(%sp)
	move.w	#\x, -(%sp)
	move.w	#1, -(%sp)
	pea	-16(%fp)
	SYS	0xA220
	lea	10(%sp), %sp
	.endm
	TEXT	mix, mixend-mix, 76
	FONT	1
	TEXT	mix, mixend-mix, 90
	FONT	2
	TEXT	mix, mixend-mix, 104
	FONT	7
	TEXT	mix, mixend-mix, 122
	FONT	0
	| mix is A, two syllables (offsets 1 and 3), then "b"
	pea	-14(%fp)		| TxtGetPreviousChar(mix, 5): 2
	move.l	#5, -(%sp)
	pea	mix(%pc)
	moveq	#5, %d2
	SYS	0xA2AB
	lea	12(%sp), %sp
	DIGIT	8
	pea	-28(%fp)		| TxtCharBounds(mix, 4): 3 to 5
	pea	-24(%fp)
	move.l	#4, -(%sp)
	pea	mix(%pc)
	moveq	#9, %d2
	SYS	0xA2AB
	lea	16(%sp), %sp
	move.l	-24(%fp), %d0
	DIGIT	20
	move.l	-28(%fp), %d0
	DIGIT	32
	pea	mix(%pc)		| FntCharsWidth(mix + 1, 4): 16, shown as 8
	addq.l	#1, (%sp)
	move.l	(%sp)+, %a0
	move.w	#4, -(%sp)
	move.l	%a0, -(%sp)
	SYS	0xA16B
	addq.l	#6, %sp
	lsr.w	#1, %d0
	DIGIT	44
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
	| A, two syllables, b, space, then four more, the last (8C 63) one that
	| only CP949 has: its second byte is an ASCII letter
mix:	.byte	0x41, 0xC7, 0xD1, 0xB1, 0xDB, 0x62, 0x20
	.byte	0xB0, 0xA1, 0xB3, 0xAA, 0xB4, 0xD9, 0x8C, 0x63, 0x20, 0x31, 0x32
mixend:
	.even
han:	.byte	0xC7, 0xD1, 0xB1, 0xDB
	.even
hrlib:	.asciz	"Sony HR Library"
	.even
