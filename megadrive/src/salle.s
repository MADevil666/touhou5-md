* Salle de musique : trace des polygones a un bit par pixel (voir salle.h). Conventions de SGDK : d0-d1/a0-a1 libres, arguments sur la pile.
        .text
        .set    SM_TSKY,16               /* TILE_USER_INDEX, premiere tuile du ciel (verifie dans salle.h) */
        .align  2
        .globl  smEdges
* void smEdges(const s16* v, u16 n, s16* span) : n cotes d'un polygone convexe, v = n + 1 sommets (x, y) ; un cote descend a droite et remonte a gauche
smEdges:
        movem.l %d2-%d7/%a2-%a3,-(%sp)
        move.l  36(%sp),%a0
        move.w  42(%sp),%a3
        move.l  44(%sp),%a2
        bra.w   .Lnext
.Ledge: movem.w (%a0),%d0-%d3
        addq.l  #4,%a0
        move.l  %a2,%a1
        cmp.w   %d1,%d3
        beq.w   .Lnext
        blt.s   1f
        addq.l  #2,%a1
        bra.s   2f
1:      exg     %d0,%d2
        exg     %d1,%d3
2:      tst.w   %d3
        ble.w   .Lnext
        cmp.w   #112,%d1
        bge.w   .Lnext
        sub.w   %d0,%d2
        ext.l   %d2
        asl.l   #8,%d2
        move.w  %d3,%d4
        sub.w   %d1,%d4
        divs.w  %d4,%d2
        swap    %d0
        move.w  #0x8000,%d0
        tst.w   %d1
        bge.s   3f
        neg.w   %d1
        muls.w  %d2,%d1
        asl.l   #8,%d1
        add.l   %d1,%d0
        moveq   #0,%d1
3:      cmp.w   #112,%d3
        ble.s   4f
        move.w  #112,%d3
4:      sub.w   %d1,%d3
        add.w   %d1,%d1
        add.w   %d1,%d1
        add.w   %d1,%a1
        ext.l   %d2
        asl.l   #8,%d2
        move.w  %d2,%d5
        swap    %d2
        move.w  %d0,%d1
        swap    %d0
        subq.w  #1,%d3
5:      move.w  %d0,(%a1)+
        addq.l  #2,%a1
        add.w   %d5,%d1
        addx.w  %d2,%d0
        dbra    %d3,5b
.Lnext: subq.w  #1,%a3
        move.w  %a3,%d0
        bpl.w   .Ledge
        movem.l (%sp)+,%d2-%d7/%a2-%a3
        rts
        .globl  smBands
* void smBands(const s16* span, u8* flags, u8* bits, s16 y0, s16 y1, const s16* ext) : remplit le polygone par rangees de 4 lignes ; flags : cases touchees (1)
* et pleines (0x80) ; bits : un bit par pixel, inutile dans les cases pleines ; ext = xmin, son y, xmax, son y
smBands:
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.l  48(%sp),%a0
        move.l  52(%sp),%a1             /* rangee de y0 */
        move.l  56(%sp),%a6             /* ligne y0 */
        move.w  62(%sp),%d6
        move.w  66(%sp),%d7
        subq.w  #1,%d7                  /* derniere ligne */
        move.w  %d6,%d0
        add.w   %d0,%d0
        add.w   %d0,%d0
        lea     (%a0,%d0.w),%a0
        lea     smLM(%pc),%a2
        lea     smRM(%pc),%a3
.Lrow:  move.w  %d6,%d5                 /* d5 = derniere ligne de la rangee ; poids fort de d6 = rangee incomplete */
        or.w    #3,%d5
        swap    %d6
        clr.w   %d6
        cmp.w   %d7,%d5
        ble.s   1f
        move.w  %d7,%d5
        addq.w  #1,%d6
1:      swap    %d6
        moveq   #3,%d4
        and.w   %d6,%d4
        beq.s   2f
        bset    #16,%d6
2:      move.w  %d5,%d4
        sub.w   %d6,%d4
        add.w   %d4,%d4
        add.w   %d4,%d4
        move.w  (%a0),%d0
        move.w  2(%a0),%d2
        move.w  (%a0,%d4.w),%d1
        move.w  2(%a0,%d4.w),%d3
        cmp.w   %d0,%d1
        bge.s   3f
        exg     %d0,%d1
3:      cmp.w   %d2,%d3
        bge.s   4f
        exg     %d2,%d3
4:      move.l  68(%sp),%a5
        move.w  2(%a5),%d4              /* le sommet extreme est dans la rangee (a une ligne pres) ? */
        addq.w  #1,%d4
        cmp.w   %d6,%d4
        blt.s   5f
        subq.w  #2,%d4
        cmp.w   %d5,%d4
        bgt.s   5f
        move.w  (%a5),%d0
5:      move.w  6(%a5),%d4
        addq.w  #1,%d4
        cmp.w   %d6,%d4
        blt.s   6f
        subq.w  #2,%d4
        cmp.w   %d5,%d4
        bgt.s   6f
        move.w  4(%a5),%d3
6:      asr.w   #3,%d0
        asr.w   #3,%d3
        cmp.w   #39,%d0
        bgt.w   .Lskip
        tst.w   %d3
        blt.w   .Lskip
        addq.w  #7,%d1
        asr.w   #3,%d1
        addq.w  #1,%d2
        asr.w   #3,%d2                  /* pleines : d1 .. d2-1 */
        lea     (%a1,%d0.w),%a4
        btst    #16,%d6
        bne.w   .Lpart
        cmp.w   %d1,%d2
        ble.w   .Lpart
        move.w  %d1,smC1
        move.w  %d2,smC2
        lea     (%a6,%d0.w),%a5         /* colonnes de gauche et de droite, si chacune tient dans une case */
        sub.w   %d2,%d3                 /* droite : d3+1 cases touchees */
        sub.w   %d1,%d2                 /* pleines : d2 */
        sub.w   %d0,%d1                 /* gauche : d1 */
        moveq   #1,%d4
        cmp.w   %d4,%d1
        bne.w   8f
        tst.w   %d3
        bne.w   8f
        or.b    %d4,(%a4)+
        moveq   #-128,%d0
        move.w  %d2,%d1
        subq.w  #1,%d1
7:      move.b  %d0,(%a4)+
        dbra    %d1,7b
        or.b    %d4,(%a4)
        addq.w  #1,%d2
        move.w  smC1,%d3                /* premier pixel de la case de gauche, de celle de droite */
        subq.w  #1,%d3
        lsl.w   #3,%d3
        move.w  smC2,%d4
        lsl.w   #3,%d4
        .irp    o,0,40,80,120           /* un bord pile sur la limite des cases pleines (rang 8 a gauche, -1 a droite) : rien a ajouter */
        move.w  (%a0)+,%d0
        sub.w   %d3,%d0
        move.b  (%a2,%d0.w),%d1
        or.b    %d1,\o(%a5)
        move.w  (%a0)+,%d0
        sub.w   %d4,%d0
        move.b  (%a3,%d0.w),%d1
        or.b    %d1,\o(%a5,%d2.w)
        .endr
        lea     160(%a6),%a6
        bra.w   .Lfin
8:      bra.s   10f
9:      or.b    %d4,(%a4)+
10:     dbra    %d1,9b
        moveq   #-128,%d0
        bra.s   12f
11:     move.b  %d0,(%a4)+
12:     dbra    %d2,11b
        tst.w   %d3
        blt.s   15f
13:     or.b    %d4,(%a4)+
        dbra    %d3,13b
15:     move.l  %d6,-(%sp)              /* de chaque cote, du bord jusqu'aux cases pleines seulement */
        move.w  smC1,%d2
        move.w  smC2,%d3
        moveq   #7,%d6
        moveq   #3,%d4
        moveq   #-1,%d7
18:     lea     (%a6,%d2.w),%a5
        move.w  (%a0)+,%d0
        move.w  %d0,%d1
        lsr.w   #3,%d1
        lea     (%a6,%d1.w),%a4
        and.w   %d6,%d0
        cmp.l   %a5,%a4
        bcc.s   20f
        move.b  (%a2,%d0.w),%d0
        or.b    %d0,(%a4)+
        cmp.l   %a5,%a4
        bcc.s   20f
19:     move.b  %d7,(%a4)+
        cmp.l   %a5,%a4
        bcs.s   19b
20:     lea     (%a6,%d3.w),%a4
        move.w  (%a0)+,%d0
        move.w  %d0,%d1
        lsr.w   #3,%d1
        sub.w   %d3,%d1
        blt.s   23f
        bra.s   22f
21:     move.b  %d7,(%a4)+
22:     dbra    %d1,21b
        and.w   %d6,%d0
        move.b  (%a3,%d0.w),%d0
        or.b    %d0,(%a4)
23:     lea     40(%a6),%a6
        dbra    %d4,18b
        move.l  (%sp)+,%d6
        move.w  66(%sp),%d7
        subq.w  #1,%d7
        bra.w   .Lfin
.Lpart: moveq   #1,%d4
        sub.w   %d0,%d3
        blt.s   .Lfill
14:     or.b    %d4,(%a4)+
        dbra    %d3,14b
.Lfill: move.w  %d5,%d4                 /* cas general : lignes entieres */
        sub.w   %d6,%d4
.Lline: move.w  (%a0)+,%d0
        move.w  (%a0)+,%d1
        cmp.w   %d0,%d1
        blt.s   16f
        move.w  %d0,%d2
        lsr.w   #3,%d2
        lea     (%a6,%d2.w),%a4
        move.w  %d1,%d3
        lsr.w   #3,%d3
        and.w   #7,%d0
        and.w   #7,%d1
        move.b  (%a2,%d0.w),%d0
        sub.w   %d2,%d3
        beq.s   17f
        or.b    %d0,(%a4)+
        moveq   #-1,%d2
        add.w   %d3,%d3
        neg.w   %d3
        jmp     smEnd+2(%pc,%d3.w)
        .rept   40
        move.b  %d2,(%a4)+
        .endr
smEnd:  move.b  (%a3,%d1.w),%d1
        or.b    %d1,(%a4)
16:     lea     40(%a6),%a6
        dbra    %d4,.Lline
.Lfin:  lea     40(%a1),%a1
        move.w  %d5,%d6
        addq.w  #1,%d6
        cmp.w   %d7,%d6
        ble.w   .Lrow
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts
17:     and.b   (%a3,%d1.w),%d0
        or.b    %d0,(%a4)
        bra.s   16b
.Lskip: move.w  %d5,%d4
        sub.w   %d6,%d4
        addq.w  #1,%d4
        mulu.w  #40,%d4
        add.w   %d4,%a6
        divu.w  #10,%d4
        add.w   %d4,%a0
        bra.s   .Lfin
        .globl  smCut
* u16 smCut(SmCut* c) : c = {f, m, sk, bits, out, exp, sky, colonnes (groupes de 4), place, tuile} ; rend 1 si la place est epuisee avant la fin de l'image
smCut:
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.l  48(%sp),%a0
        move.w  28(%a0),%d6             /* case courante, 0-1119 */
        move.w  30(%a0),%d5             /* place */
        move.w  32(%a0),%d4             /* mot de carte de la prochaine tuile de bord */
        movem.l (%a0),%a1-%a6           /* a1 = etats, a2 = carte, a3 = carte du ciel, a4 = bits, a5 = sortie, a6 = table */
        move.w  34(%a0),%d7             /* cases restantes dans la rangee */
1:      moveq   #3,%d0
        and.w   %d7,%d0
        bne.w   4f
        move.l  (%a1),%d0
        bne.w   2f
        clr.l   (%a2)+
        clr.l   (%a2)+
        bra.w   3f
2:      and.l   #0x80808080,%d0
        cmp.l   #0x80808080,%d0
        bne.w   4f
        move.l  (%a3),(%a2)+
        move.l  4(%a3),(%a2)+
3:      addq.l  #4,%a1
        addq.l  #8,%a3
        addq.l  #4,%a4
        addq.w  #4,%d6
        subq.w  #4,%d7
        bra.w   8f
4:      move.b  (%a1)+,%d0
        beq.w   6f
        bmi.w   5f
        tst.w   %d5
        bne.w   7f
        subq.l  #1,%a1                  /* plus de place : on reprendra ici */
        bra.w   10f
5:      move.w  (%a3),(%a2)+
        bra.w   62f
6:      clr.w   (%a2)+
62:     addq.l  #2,%a3
        addq.l  #1,%a4
        addq.w  #1,%d6
        subq.w  #1,%d7
        bra.w   8f
7:      moveq   #0,%d0
        move.w  (%a3)+,%d0
        sub.w   #SM_TSKY,%d0
        lsl.w   #5,%d0
        move.l  24(%a0),%a1
        exg     %a1,%d0
        add.l   %d0,%a1                 /* tuile du ciel */
        .irp    o,0,40,80,120
        moveq   #0,%d0
        move.b  \o(%a4),%d0
        add.w   %d0,%d0
        add.w   %d0,%d0
        move.l  (%a6,%d0.w),%d0
        move.l  (%a1)+,%d1
        and.l   %d0,%d1
        move.l  %d1,(%a5)+
        and.l   (%a1)+,%d0
        move.l  %d0,(%a5)+
        .endr
        move.l  smFlg,%a1
        move.w  %d4,(%a2)+
        addq.w  #1,%d4
        addq.l  #1,%a4
        subq.w  #1,%d5
        addq.w  #1,%d6
        subq.w  #1,%d7
        lea     (%a1,%d6.w),%a1
8:      tst.w   %d7
        bne.w   1b
        moveq   #40,%d7
        lea     120(%a4),%a4
        cmp.w   #1120,%d6
        blt.w   1b
        moveq   #0,%d0
        bra.w   11f
10:     moveq   #1,%d0
11:     movem.l %a1-%a5,(%a0)
        move.w  %d6,28(%a0)
        move.w  %d5,30(%a0)
        move.w  %d4,32(%a0)
        move.w  %d7,34(%a0)
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts
        .lcomm  smC1,2
        .lcomm  smC2,2
        .comm   smFlg,4
smLM:   .byte   0xFF,0x7F,0x3F,0x1F,0x0F,0x07,0x03,0x01,0       /* ce zero sert aussi de rang -1 a smRM */
smRM:   .byte   0x80,0xC0,0xE0,0xF0,0xF8,0xFC,0xFE,0xFF
        .align  2
        .globl  smClear
* void smClear(void* p, u16 n) : n fois 40 octets a zero
smClear:
        movem.l %d2-%d7/%a2-%a4,-(%sp)
        move.l  40(%sp),%a0
        move.w  46(%sp),%d7
        move.w  %d7,%d0
        mulu.w  #40,%d0
        adda.l  %d0,%a0
        subq.w  #1,%d7
        moveq   #0,%d0
        moveq   #0,%d1
        moveq   #0,%d2
        moveq   #0,%d3
        moveq   #0,%d4
        moveq   #0,%d5
        moveq   #0,%d6
        move.l  %d0,%a1
        move.l  %d0,%a2
        move.l  %d0,%a3
9:      movem.l %d0-%d6/%a1-%a3,-(%a0)
        dbra    %d7,9b
        movem.l (%sp)+,%d2-%d7/%a2-%a4
        rts
