// Tirs du joueur : deplacement + classement par bandes de 32 lignes, puis dessin. Tableau compact : le dernier remplace celui qui sort.
// Shot (20 octets) : 0 x, 2 y (10.6, +4 px), 4 vx, 6 vy, 8 attribut, 10 degats, 11 type, 12 age, 13 angle, 14 -, 16 suivant ; y = 0x8000 : a supprimer
    .text
    .align 2
    .equ LIM, 232*64
// void shots_move(Shot* s, Shot** row, u16* count) ; shots_half(..., u32 impair) : un tir sur deux, avec un pas double
    .globl shots_move
shots_move:
    move.l  4(%sp),%a0
    move.l  8(%sp),%a1
    move.l  12(%sp),%d0
    movem.l %d2-%d6/%a2-%a3,-(%sp)
    move.l  %d0,%a2
    moveq   #0,%d0
    move.l  %a1,%a3
    .rept 8
    move.l  %d0,(%a3)+
    .endr
    move.w  (%a2),%d6
    move.w  %d6,%d0
    mulu.w  #20,%d0
    lea     (%a0,%d0.l),%a3         // fin
    move.w  #LIM,%d4
    moveq   #0x1C,%d5
    bra.s   2f
1:  movem.w (%a0),%d0-%d3
    add.w   %d2,%d0
    add.w   %d3,%d1
    cmp.w   %d4,%d0
    bcc.s   3f
    cmp.w   %d4,%d1
    bcc.s   3f
    movem.w %d0-%d1,(%a0)
    addq.b  #1,12(%a0)
    moveq   #0,%d2
    move.b  2(%a0),%d2
    lsr.w   #1,%d2
    and.w   %d5,%d2
    move.l  (%a1,%d2.w),16(%a0)
    move.l  %a0,(%a1,%d2.w)
    lea     20(%a0),%a0
2:  cmp.l   %a3,%a0
    bcs.s   1b
    move.w  %d6,(%a2)
    movem.l (%sp)+,%d2-%d6/%a2-%a3
    rts
3:  subq.w  #1,%d6                  // sorti ou consomme : le dernier prend la place et reste a traiter
    lea     -20(%a3),%a3
    movem.l (%a3),%d0-%d3
    movem.l %d0-%d3,(%a0)
    bra.s   2b

    .globl shots_half
shots_half:
    move.l  4(%sp),%a0
    move.l  8(%sp),%a1
    move.l  12(%sp),%d0
    movem.l %d2-%d6/%a2-%a3,-(%sp)
    move.l  %d0,%a2
    moveq   #0,%d0
    move.l  %a1,%a3
    .rept 8
    move.l  %d0,(%a3)+
    .endr
    move.w  (%a2),%d6
    move.w  %d6,%d0
    mulu.w  #20,%d0
    lea     (%a0,%d0.l),%a3         // fin
    tst.w   46(%sp)
    beq.s   0f
    lea     20(%a0),%a0
0:
    move.w  #LIM,%d4
    moveq   #0x1C,%d5
    bra.s   2f
1:  movem.w (%a0),%d0-%d3
    add.w   %d2,%d2
    add.w   %d3,%d3
    add.w   %d2,%d0
    add.w   %d3,%d1
    cmp.w   %d4,%d0
    bcc.s   3f
    cmp.w   %d4,%d1
    bcc.s   3f
    movem.w %d0-%d1,(%a0)
    addq.b  #1,12(%a0)
    moveq   #0,%d2
    move.b  2(%a0),%d2
    lsr.w   #1,%d2
    and.w   %d5,%d2
    move.l  (%a1,%d2.w),16(%a0)
    move.l  %a0,(%a1,%d2.w)
    lea     40(%a0),%a0
2:  cmp.l   %a3,%a0
    bcs.s   1b
    move.w  %d6,(%a2)
    movem.l (%sp)+,%d2-%d6/%a2-%a3
    rts
3:  subq.w  #1,%d6                  // sorti ou consomme : le dernier prend la place et reste a traiter
    lea     -20(%a3),%a3
    movem.l (%a3),%d0-%d3
    movem.l %d0-%d3,(%a0)
    bra.s   2b

    .globl shots_draw
shots_draw:                         // u16 shots_draw(Shot* s, u16 n, VDPSprite* sat, u16 index, u16 stride) ; deux images, alternees selon l'age du tir
    move.l  4(%sp),%a0
    move.l  8(%sp),%d0
    move.l  12(%sp),%a1
    move.l  16(%sp),%d1
    movem.l %d2-%d6/%a2-%a3,-(%sp)
    move.l  48(%sp),%a2             // pas : 20 ou 40 octets
    lea     xy_tab+18,%a3           // position -> coordonnee de sprite, voir bullets.s
    move.w  #0xFFC0,%d6
    move.w  #0x8000,%d4
    move.w  #0x0500,%d5
    bra.s   2f
1:  move.w  2(%a0),%d2
    cmp.w   %d4,%d2
    beq.s   3f
    cmp.w   #80,%d1
    bcc.s   4f
    addq.w  #1,%d1
    and.w   %d6,%d2
    move.w  (%a3,%d2.w),(%a1)+
    move.w  %d5,%d2
    or.w    %d1,%d2
    move.w  %d2,(%a1)+
    moveq   #1,%d2
    and.b   12(%a0),%d2
    add.w   %d2,%d2
    add.w   %d2,%d2
    add.w   8(%a0),%d2
    move.w  %d2,(%a1)+
    move.w  (%a0),%d2
    and.w   %d6,%d2
    move.w  (%a3,%d2.w),(%a1)+
3:  adda.l  %a2,%a0
2:  dbra    %d0,1b
4:  move.w  %d1,%d0
    movem.l (%sp)+,%d2-%d6/%a2-%a3
    rts
