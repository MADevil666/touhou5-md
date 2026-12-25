// Ennemis, cas courant : une instruction de script deja lancee (deplacement, defilement ou attente), rien ne touche l'ennemi et il ne tire pas.
// u32 en_run(Enemy* e, Enemy* fin) : traite les ennemis a la suite ; rend 0 a la fin, ou l'ennemi que le code C doit finir, a l'etape ec.st :
//   0 rien n'est fait (nouvelle instruction)   1 contact avec le joueur   2 touche par un tir, ou bombe   3 tir automatique (afcur deja avance)
// Enemy (62 octets) : 0 on, 1 age, 3 frame, 11 clip, 15 damageable, 16 kills, 17 autofire, 18 afcur, 19 afint, 23 run, 24 mx, 26 my, 28 ip, 30 x, 32 y, 34 vx, 36 vy, 38 hp, 60 dur, 61 len
// run : 0 voir le script, 1 se deplace, 2 suit le defilement du decor, 3 attend
    .text
    .align 2
    .equ E_SIZE, 62
    .equ C_GONE, 2
    .equ C_PX,   4
    .equ C_PY,   6
    .equ C_RY,   8
    .equ C_BOMB, 10
    .globl en_run
en_run:
    movem.l %d2-%d7/%a2-%a4,-(%sp)
    move.l  40(%sp),%a0
    move.l  44(%sp),%a1
    lea     ec,%a4
    lea     row,%a2
    move.w  #18*64,%d7              // largeur de la boite, 10.6
    bra.s   .Ltest
.Lout:
    clr.b   (%a0)
    addq.w  #1,C_GONE(%a4)
.Lnext:
    lea     E_SIZE(%a0),%a0
.Ltest:
    cmp.l   %a1,%a0
    bcc     .Lend
    tst.b   (%a0)
    beq.s   .Lnext
    move.b  23(%a0),%d0
    beq     .Lst0
    movem.w 30(%a0),%d2-%d5
    subq.b  #2,%d0
    bhi.s   3f
    bne.s   1f
    move.w  scrollDelta,%d5
    move.w  %d5,36(%a0)
1:  add.w   %d4,%d2
    add.w   %d5,%d3
    movem.w %d2-%d3,30(%a0)
    move.b  11(%a0),%d1
    lsr.b   #1,%d1
    bcc.s   2f
    move.w  %d2,%d0
    add.w   #256,%d0
    cmp.w   #416*16,%d0
    bcc.s   .Lout
2:  lsr.b   #1,%d1
    bcc.s   3f
    move.w  %d3,%d0
    add.w   #256,%d0
    cmp.w   #400*16,%d0
    bcc.s   .Lout
3:  move.b  3(%a0),%d0
    cmp.b   60(%a0),%d0
    bcc   .Lfini
    addq.b  #1,3(%a0)
.Lsuite:
    addq.b  #1,1(%a0)
    muls.w  #2389,%d2               // PX()
    swap    %d2
    muls.w  #2389,%d3
    swap    %d3
    movem.w %d2-%d3,24(%a0)
    tst.b   16(%a0)
    beq.s   4f
    move.w  %d2,%d0
    sub.w   C_PX(%a4),%d0
    addq.w  #6,%d0
    cmp.w   #12,%d0
    bhi.s   4f
    move.w  %d3,%d0
    sub.w   C_PY(%a4),%d0
    addq.w  #6,%d0
    cmp.w   #12,%d0
    bls     .Lst1
4:  tst.b   15(%a0)
    beq     .Ltir
    cmp.w   #-1,38(%a0)
    beq     .Ltir
    move.w  %d2,%d0
    addq.w  #8,%d0
    cmp.w   #240,%d0
    bhi     .Ltir
    move.w  %d3,%d0
    addq.w  #8,%d0
    cmp.w   #222,%d0
    bhi     .Ltir
    tst.w   C_BOMB(%a4)
    bne     .Lst2
    move.w  C_RY(%a4),%d6           // tirs des deux bandes de 32 lignes que la boite peut toucher
    addq.w  #4,%d3
    move.w  %d3,%d4
    sub.w   %d6,%d4                 // haut de la boite
    add.w   %d6,%d3                 // bas
    moveq   #-32,%d0
    and.w   %d0,%d3
    lsr.w   #3,%d3                  // bande * 4
    move.w  %d4,%d1
    bpl.s   5f
    moveq   #0,%d1
5:  and.w   %d0,%d1
    lsr.w   #3,%d1
    move.l  (%a2,%d1.w),%d0
    cmp.w   %d1,%d3
    bne.s   6f
    moveq   #0,%d3
    bra.s   7f
6:  move.l  (%a2,%d3.w),%d3
7:  move.l  %d0,%d1
    or.l    %d3,%d1
    beq.s   .Lrate                  // aucun tir dans ces bandes
    subq.w  #5,%d2
    lsl.w   #6,%d2
    lsl.w   #6,%d4
    lsl.w   #7,%d6
    move.l  %d0,%a3
    tst.l   %d0
    beq.s   9f
8:  move.w  (%a3),%d0
    sub.w   %d2,%d0
    cmp.w   %d7,%d0
    bls.s   .Lpres
.Lsuiv:
    move.l  16(%a3),%d0
    move.l  %d0,%a3
    bne.s   8b                      // drapeaux du premier move : movea ne les change pas
9:  move.l  %d3,%a3
    move.l  %d3,%d0
    beq.s   .Lrate
    moveq   #0,%d3
    bra.s   8b
.Lpres:
    move.w  2(%a3),%d0
    sub.w   %d4,%d0
    cmp.w   %d6,%d0
    bhi.s   .Lsuiv
    bra.s   .Lst2
.Lrate:
    addq.w  #1,zako
.Ltir:
    tst.b   17(%a0)
    beq     .Lnext
    move.b  18(%a0),%d0
    addq.b  #1,%d0
    move.b  %d0,18(%a0)
    cmp.b   19(%a0),%d0
    bcs     .Lnext
    moveq   #3,%d0
    bra.s   .Lrend
.Lfini:                             // instruction terminee : la suivante sera lue a la prochaine image
    clr.b   3(%a0)
    moveq   #0,%d0
    move.b  61(%a0),%d0
    add.w   %d0,28(%a0)
    clr.b   23(%a0)
    bra     .Lsuite
.Lend:
    suba.l  %a0,%a0
.Lst0:
    moveq   #0,%d0
    bra.s   .Lrend
.Lst1:
    moveq   #1,%d0
    bra.s   .Lrend
.Lst2:
    moveq   #2,%d0
.Lrend:
    move.w  %d0,(%a4)
    move.l  %a0,%d0
    movem.l (%sp)+,%d2-%d7/%a2-%a4
    rts
