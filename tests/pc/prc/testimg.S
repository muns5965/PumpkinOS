| 68K application for checking ImgLib: decodes three pictures held in the
| program and draws them. The digit after each is 0 when it was read.
	.macro	SYS num
	trap	#15
	.word	\num
	.endm
	| ref -2, handle -4, width -6, height -8, digit -10
	.macro	PICTURE file, len, maxw, x, y
	clr.w	-4(%fp)
	pea	-4(%fp)
	move.w	-2(%fp), -(%sp)
	SYS	0xA805			| ImgLibCreate
	addq.l	#6, %sp
	move.w	#\len, -(%sp)
	pea	\file(%pc)
	move.w	-4(%fp), -(%sp)
	move.w	-2(%fp), -(%sp)
	SYS	0xA806			| ImgLibAppend
	lea	10(%sp), %sp
	pea	-8(%fp)
	pea	-6(%fp)
	move.w	#\maxw, -(%sp)
	move.w	-4(%fp), -(%sp)
	move.w	-2(%fp), -(%sp)
	SYS	0xA807			| ImgLibDecode
	lea	14(%sp), %sp
	tst.w	%d0
	sne	%d0
	and.b	#1, %d0
	add.b	#'0', %d0
	move.b	%d0, -10(%fp)
	move.w	-8(%fp), -(%sp)		| height
	move.w	-6(%fp), -(%sp)		| width
	clr.l	-(%sp)			| srcX, srcY
	move.w	#\y, -(%sp)
	move.w	#\x, -(%sp)
	move.w	-4(%fp), -(%sp)
	move.w	-2(%fp), -(%sp)
	SYS	0xA808			| ImgLibDraw
	lea	16(%sp), %sp
	move.w	-4(%fp), -(%sp)
	move.w	-2(%fp), -(%sp)
	SYS	0xA809			| ImgLibDestroy
	addq.l	#4, %sp
	move.w	#\y, -(%sp)
	move.w	#\x+40, -(%sp)
	move.w	#1, -(%sp)
	pea	-10(%fp)
	SYS	0xA220			| WinDrawChars
	lea	10(%sp), %sp
	.endm
	.text
	.globl	start
start:
	link.w	%fp, #-48
	pea	-22(%fp)
	pea	-18(%fp)
	pea	-14(%fp)
	SYS	0xA08F			| SysAppStartup
	lea	12(%sp), %sp
	move.l	-14(%fp), %a0
	tst.w	(%a0)			| only sysAppLaunchCmdNormalLaunch
	bne	quit
	SYS	0xA206			| WinEraseWindow
	clr.w	-2(%fp)
	pea	-2(%fp)
	pea	lib(%pc)
	SYS	0xA0BA			| SysLibFind
	addq.l	#8, %sp
	PICTURE	tall, tallend-tall, 320, 10, 10
	PICTURE	wide, wideend-wide, 40, 10, 70
	PICTURE	png, pngend-png, 320, 10, 90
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
	move.l	-22(%fp), -(%sp)
	move.l	-18(%fp), -(%sp)
	move.l	-14(%fp), -(%sp)
	SYS	0xA090			| SysAppExit
	lea	12(%sp), %sp
	moveq	#0, %d0
	unlk	%fp
	rts
lib:	.asciz	"ImgLib"
	.even
tall:	.incbin	"out/img_tall.bmp"
tallend:
	.even
wide:	.incbin	"out/img_wide.bmp"
wideend:
	.even
png:	.incbin	"out/img_png.png"
pngend:
	.even
