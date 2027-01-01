| ol_scd.s - OpenLara32X_SDFX_X5 / _X7: the level's sound effects on the Sega CD's PCM chip (the owner, 31 Dec 2026: "X5 and X7
|   < use the SegaCD for sound effect and cdda").  Part of the Sub-CPU program (cd.s includes it, in the X series' build only):
|   the program runs from program memory 0x6000 on, wherever it was linked, so every address in it is PC-relative.
|
|   The bank: <LEVEL>.PCM (tools/ol_sfx_scd.py) at 0x10000-0xBFFFF - program memory, then the Word RAM (2M mode, the Sub-CPU's).
|   The commands (main comm port; the 68000's side: sd/ol_sd.c c_scd, c_fx):
|     W  the effects stop, the Word RAM to the 68000
|     L  0x8010 = where (x 64 KB, 0: it stays), 0x8012 = how many 32 KB: the Word RAM is back - copy it there
|     G  the bank is whole: the effects start
|     X  0x8010 = how many requests (1 or 2), 0x8014 and 0x8018: the requests - sfx.inc's 32 bits:
|        op << 30 (1 play, 2 stop the sound, 3 stop all) | mode << 28 (0 one of it, 1 from its start again, 2 loop) |
|        pitch << 16 (128 = the sound's own) | volume << 8 (0-64) | sound
|   The chip has 8 voices and 64 KB of its own: each voice has 8 KB of it, 0x1F00 bytes as a ring, then FF, the chip's loop mark.
|   The timer's interrupt (level 3, every 7.8 ms) takes the requests and keeps each ring written up to 2 KB ahead of where the
|   chip reads; a sound that is over has zeros after it, and its voice is switched off once they are reached.
|   The waits after the chip's registers and the byte writes to its memory are as in Doom 32X Resurrection's driver
|   (Victor Luchits), which runs on the console; the code is this project's.

        .equ    SV,     0xF000          /* the voices: 8 x 32 bytes */
        .equ    V_SRC,  0               /* l: the next byte to write into the ring */
        .equ    V_LEFT, 4               /* l: the sound's bytes not written yet */
        .equ    V_BEG,  8               /* l */
        .equ    V_LEN,  12              /* l */
        .equ    V_W,    16              /* w: the ring's place to write */
        .equ    V_R,    18              /* w: ... where the chip read last time */
        .equ    V_A,    20              /* w: written and not read yet */
        .equ    V_T,    22              /* w: -1, or the sound's last bytes still to be read */
        .equ    V_ON,   24              /* b */
        .equ    V_VOL,  25              /* b */
        .equ    V_IDX,  26              /* b */
        .equ    V_LOOP, 27              /* b */
        .equ    SG,     0xF100          /* the rest */
        .equ    G_OFF,  0               /* b: the chip's ON/OFF register (1 = off) */
        .equ    G_RUN,  1               /* b: a bank is there */
        .equ    G_HEAD, 2               /* b: the queue, x 4 */
        .equ    G_TAIL, 3               /* b */
        .equ    G_N,    4               /* w: sounds */
        .equ    G_FD,   6               /* w: the chip's step at a sound's own pitch */
        .equ    G_SET,  8               /* b: the chip and the timer are set up */
        .equ    SQ,     0xF180          /* the queue: 32 requests */
        .equ    BANK,   0x10000
        .equ    RING,   0x1F00
        .equ    AHEAD,  2048
        .equ    PCM,    0xFF0000
        .equ    SCD_GAIN, 255           /* the chip's envelope (0-255) at the engine's full volume */

| ---------------------------------------------------------------- the commands
ScdGive:                                /* W */
        lea     SG.l,a1
        clr.b   G_RUN(a1)
        tst.b   G_SET(a1)
        bne.b   1f
        bsr     ScdSetup
1:
        move    #0x2700,sr
        move.b  #0xFF,G_OFF(a1)
        move.b  #0xFF,PCM+0x11
        bsr     ScdForget
        move    #0x2000,sr
        bset    #0,0x8003.w             /* RET: the Word RAM is the 68000's */
        move.b  #'D,0x800F.w
        bra     WaitAck

ScdCopy:                                /* L */
        move.l  #2000000,d1
1:
        btst    #1,0x8003.w             /* DMNA: given back */
        bne.b   2f
        subq.l  #1,d1
        bne.b   1b
        move.b  #'E,0x800F.w
        bra     WaitAck
2:
        moveq   #0,d0
        move.w  0x8010.w,d0
        beq.b   5f
        swap    d0
        movea.l d0,a1
        lea     0x80000.l,a0
        move.w  0x8012.w,d1
        beq.b   5f
        subq.w  #1,d1
3:
        move.w  #1023,d0                /* 32 KB */
4:
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        move.l  (a0)+,(a1)+
        dbra    d0,4b
        dbra    d1,3b
5:
        move.b  #'D,0x800F.w
        bra     WaitAck

ScdGo:                                  /* G */
        lea     SG.l,a1
        lea     BANK.l,a0
        cmpi.l  #0x53434442,(a0)        /* 'SCDB' */
        bne.b   1f
        move.w  4(a0),G_N(a1)
        move.w  6(a0),G_FD(a1)
        move.b  #1,G_RUN(a1)
        move.b  #'D,0x800F.w
        bra     WaitAck
1:
        move.b  #'E,0x800F.w
        bra     WaitAck

ScdPlay:                                /* X */
        lea     SG.l,a1
        lea     SQ.l,a0
        move.l  0x8014.w,d1
        bsr     ScdPut
        cmpi.w  #2,0x8010.w
        bcs.b   1f
        move.l  0x8018.w,d1
        bsr     ScdPut
1:
        move.b  #'D,0x800F.w
        bra     WaitAck

ScdPut:                                 /* d1 into the queue; full: dropped */
        moveq   #0,d0
        move.b  G_HEAD(a1),d0
        move.l  d1,0(a0,d0.w)
        addq.b  #4,d0
        andi.b  #0x7C,d0
        cmp.b   G_TAIL(a1),d0
        beq.b   1f
        move.b  d0,G_HEAD(a1)
1:
        rts

| ---------------------------------------------------------------- the chip and the timer, once (a1 = SG, kept)
ScdSetup:                               /* (the BIOS' interrupts go on: clearing 64 KB takes 0.2 s) */
        move.b  #0xFF,G_OFF(a1)
        move.b  #0xFF,PCM+0x11          /* every voice off */
        bsr     ScdWait
        moveq   #15,d2                  /* the chip's memory: zeros, and the loop marks behind each ring */
1:
        move.b  d2,d0
        ori.b   #0x80,d0
        move.b  d0,PCM+0x0F
        bsr     ScdWait
        lea     PCM+0x2001,a0
        move.w  #0x0FFF,d1
        moveq   #0,d3
2:
        move.b  #0x80,d0
        btst    #0,d2
        beq.b   3f
        cmpi.w  #0x0F00,d3
        bcs.b   3f
        moveq   #-1,d0
3:
        move.b  d0,(a0)
        addq.l  #2,a0
        addq.w  #1,d3
        dbra    d1,2b
        dbra    d2,1b
        bsr     ScdForget
        move    #0x2700,sr
        move.w  #0x4EF9,0x5F82.w        /* _LEVEL3: the timer */
        lea     ScdTimer(pc),a0
        move.l  a0,0x5F84.w
        move.w  #255,0x8030.w           /* 255 x 30.72 us */
        move.w  0x8032.w,d0
        ori.w   #0x0008,d0
        move.w  d0,0x8032.w
        move.b  #1,G_SET(a1)
        move    #0x2000,sr
        rts

ScdForget:                              /* every voice free, the queue empty (interrupts off; a1 = SG, kept) */
        lea     SV.l,a0
        moveq   #63,d0
1:
        clr.l   (a0)+
        dbra    d0,1b
        clr.b   G_HEAD(a1)
        clr.b   G_TAIL(a1)
        rts

ScdWait:                                /* the chip takes a register in its own time */
        move.l  d1,-(sp)
        moveq   #20,d1
1:
        dbra    d1,1b
        move.l  (sp)+,d1
        rts

| ---------------------------------------------------------------- every 7.8 ms
ScdTimer:
        movem.l d0-d7/a0-a5,-(sp)
        lea     SG.l,a5
        tst.b   G_RUN(a5)
        beq     9f
1:
        moveq   #0,d0
        move.b  G_TAIL(a5),d0
        cmp.b   G_HEAD(a5),d0
        beq.b   2f
        lea     SQ.l,a0
        move.l  0(a0,d0.w),d6
        addq.b  #4,d0
        andi.b  #0x7C,d0
        move.b  d0,G_TAIL(a5)
        bsr     ScdReq
        bra.b   1b
2:
        lea     SV.l,a4
        moveq   #0,d7                   /* the voice */
3:
        tst.b   V_ON(a4)
        beq     8f
        lea     PCM+0x21,a0             /* where the chip reads: low byte, high byte */
        move.w  d7,d0
        lsl.w   #2,d0
        adda.w  d0,a0
4:
        move.b  2(a0),d0
        move.b  (a0),d1
        move.b  2(a0),d2
        cmp.b   d0,d2
        bne.b   4b
        lsl.w   #8,d0
        move.b  d1,d0
        andi.w  #0x1FFF,d0              /* in the voice's 8 KB */
        cmpi.w  #RING,d0
        bcs.b   5f
        moveq   #0,d0                   /* on the loop mark */
5:
        move.w  d0,d1
        sub.w   V_R(a4),d1
        bpl.b   6f
        addi.w  #RING,d1
6:
        move.w  d0,V_R(a4)              /* d1: read since the last time */
        tst.w   V_T(a4)
        bmi.b   7f
        sub.w   d1,V_T(a4)
        bgt.b   7f
        bsr     ScdOff                  /* the sound is over */
        bra.b   8f
7:
        sub.w   d1,V_A(a4)
        bpl.b   10f
        clr.w   V_A(a4)                 /* (the interrupt came far too late) */
        andi.w  #0x1FFC,d0
        move.w  d0,V_W(a4)
10:
        move.w  #AHEAD,d5
        sub.w   V_A(a4),d5
        andi.w  #0xFFFC,d5
        ble.b   8f
        cmpi.w  #512,d5
        bls.b   11f
        move.w  #512,d5
11:
        bsr     ScdFill
8:
        lea     32(a4),a4
        addq.w  #1,d7
        cmpi.w  #8,d7
        bne     3b
9:
        movem.l (sp)+,d0-d7/a0-a5
        rte

ScdOff:                                 /* voice d7 (a4) off */
        clr.b   V_ON(a4)
        bset    d7,G_OFF(a5)
        move.b  G_OFF(a5),PCM+0x11
        bra     ScdWait

| a request, d6
ScdReq:
        move.l  d6,d0
        rol.l   #2,d0
        andi.w  #3,d0
        cmpi.w  #1,d0
        beq.b   3f
        cmpi.w  #2,d0
        beq.b   1f
        cmpi.w  #3,d0
        bne.b   9f
        move.b  #0xFF,G_OFF(a5)         /* all off */
        move.b  #0xFF,PCM+0x11
        lea     SV.l,a4
        moveq   #7,d0
0:
        clr.b   V_ON(a4)
        lea     32(a4),a4
        dbra    d0,0b
9:
        rts
1:                                      /* stop the sound */
        lea     SV.l,a4
        moveq   #0,d7
2:
        tst.b   V_ON(a4)
        beq.b   21f
        cmp.b   V_IDX(a4),d6
        bne.b   21f
        bsr     ScdOff
21:
        lea     32(a4),a4
        addq.w  #1,d7
        cmpi.w  #8,d7
        bne.b   2b
        rts
3:                                      /* play */
        moveq   #0,d0
        move.b  d6,d0
        cmp.w   G_N(a5),d0
        bcc.b   9b
        lsl.w   #3,d0
        lea     BANK+8,a2
        adda.w  d0,a2                   /* the sound's entry */
        tst.l   4(a2)
        beq.b   9b
        move.l  d6,d4
        lsr.w   #8,d4
        andi.w  #0x7F,d4                /* d4: volume */
        lea     SV.l,a4                 /* does it play already? */
        moveq   #0,d7
4:
        tst.b   V_ON(a4)
        beq.b   5f
        cmp.b   V_IDX(a4),d6
        bne.b   5f
        move.b  d4,V_VOL(a4)
        btst    #28,d6                  /* mode 1: from its start again */
        bne.b   10f
        bra     ScdRegs                 /* mode 0, 2: only the volume and the pitch */
5:
        lea     32(a4),a4
        addq.w  #1,d7
        cmpi.w  #8,d7
        bne.b   4b
        lea     SV.l,a4                 /* a free voice, or the quietest */
        moveq   #0,d7
        suba.l  a3,a3
        moveq   #0,d5
6:
        tst.b   V_ON(a4)
        beq.b   10f
        cmpa.l  #0,a3
        beq.b   7f
        move.b  V_VOL(a4),d0
        cmp.b   V_VOL(a3),d0
        bcc.b   8f
7:
        movea.l a4,a3
        move.w  d7,d5
8:
        lea     32(a4),a4
        addq.w  #1,d7
        cmpi.w  #8,d7
        bne.b   6b
        cmp.b   V_VOL(a3),d4
        bcs     9b                      /* quieter than all of them */
        movea.l a3,a4
        move.w  d5,d7
10:                                     /* start it on voice d7 (a4) */
        bsr     ScdOff
        move.l  (a2),d0
        addi.l  #BANK,d0
        move.l  d0,V_SRC(a4)
        move.l  d0,V_BEG(a4)
        move.l  4(a2),d0
        move.l  d0,V_LEFT(a4)
        move.l  d0,V_LEN(a4)
        clr.l   V_W(a4)                 /* V_W, V_R */
        clr.w   V_A(a4)
        move.w  #-1,V_T(a4)
        move.b  d4,V_VOL(a4)
        move.b  d6,V_IDX(a4)
        btst    #29,d6
        sne     V_LOOP(a4)
        move.w  #1024,d5
        bsr     ScdFill
        bsr     ScdRegs
        moveq   #0,d0
        move.b  d0,PCM+0x09             /* the loop: the voice's own 8 KB */
        bsr     ScdWait
        move.w  d7,d0
        lsl.w   #5,d0
        move.b  d0,PCM+0x0B
        bsr     ScdWait
        move.b  d0,PCM+0x0D             /* and its start */
        bsr     ScdWait
        move.b  #1,V_ON(a4)
        bclr    d7,G_OFF(a5)
        move.b  G_OFF(a5),PCM+0x11
        bra     ScdWait

ScdRegs:                                /* voice d7 (a4): the volume, and the pitch of the request d6 */
        move.w  d7,d0
        ori.b   #0xC0,d0
        move.b  d0,PCM+0x0F
        bsr     ScdWait
        moveq   #0,d0
        move.b  V_VOL(a4),d0
        mulu.w  #SCD_GAIN,d0
        lsr.w   #6,d0
        move.b  d0,PCM+0x01
        bsr     ScdWait
        move.b  #0xFF,PCM+0x03          /* both sides */
        bsr     ScdWait
        move.l  d6,d0
        swap    d0
        andi.w  #0xFF,d0
        mulu.w  G_FD(a5),d0
        lsr.l   #7,d0
        move.b  d0,PCM+0x05
        bsr     ScdWait
        lsr.w   #8,d0
        move.b  d0,PCM+0x07
        bra     ScdWait

| d5 bytes (a multiple of 4) more into voice d7's ring (a4): the sound, its start again if it loops, zeros when it is over
ScdFill:
        movem.l d2-d4/a2-a3,-(sp)
1:
        move.l  V_LEFT(a4),d0
        bne.b   2f
        tst.b   V_LOOP(a4)
        beq.b   2f
        move.l  V_BEG(a4),V_SRC(a4)
        move.l  V_LEN(a4),d0
        move.l  d0,V_LEFT(a4)
2:
        move.w  V_W(a4),d1
        move.w  #0x1000,d2              /* to the end of the chip's 4 KB window */
        move.w  d1,d3
        andi.w  #0x0FFF,d3
        sub.w   d3,d2
        move.w  #RING,d4                /* to the end of the ring */
        sub.w   d1,d4
        cmp.w   d4,d2
        bls.b   3f
        move.w  d4,d2
3:
        cmp.w   d5,d2
        bls.b   4f
        move.w  d5,d2
4:
        tst.l   d0
        beq.b   5f
        cmpi.l  #0x8000,d0
        bcc.b   5f
        cmp.w   d0,d2
        bls.b   5f
        move.w  d0,d2
5:                                      /* d2 bytes now, at least 4 */
        move.w  d1,d4                   /* the window: 2 to a voice */
        rol.w   #4,d4
        andi.w  #1,d4
        add.w   d7,d4
        add.w   d7,d4
        ori.b   #0x80,d4
        move.b  d4,PCM+0x0F
        bsr     ScdWait
        lea     PCM+0x2001,a3
        add.w   d3,d3
        adda.w  d3,a3
        move.w  d2,d3
        lsr.w   #2,d3
        subq.w  #1,d3
        tst.l   d0
        beq.b   7f
        movea.l V_SRC(a4),a2
6:
        move.b  (a2)+,(a3)+
        addq.l  #1,a3
        move.b  (a2)+,(a3)+
        addq.l  #1,a3
        move.b  (a2)+,(a3)+
        addq.l  #1,a3
        move.b  (a2)+,(a3)+
        addq.l  #1,a3
        dbra    d3,6b
        move.l  a2,V_SRC(a4)
        moveq   #0,d0
        move.w  d2,d0
        sub.l   d0,V_LEFT(a4)
        bra.b   9f
7:                                      /* over: zeros; what is ahead of the chip now is the sound's last */
        tst.w   V_T(a4)
        bpl.b   71f
        move.w  V_A(a4),V_T(a4)
71:
        move.b  #0x80,d0
8:
        move.b  d0,(a3)
        addq.l  #2,a3
        move.b  d0,(a3)
        addq.l  #2,a3
        move.b  d0,(a3)
        addq.l  #2,a3
        move.b  d0,(a3)
        addq.l  #2,a3
        dbra    d3,8b
9:
        add.w   d2,V_A(a4)
        add.w   d2,d1
        cmpi.w  #RING,d1
        bne.b   91f
        moveq   #0,d1
91:
        move.w  d1,V_W(a4)
        sub.w   d2,d5
        bgt     1b
        movem.l (sp)+,d2-d4/a2-a3
        rts
