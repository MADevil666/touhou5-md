// Moteur de boulettes v2 : deplacement + collision + graze + rendu tilemap, en une seule passe.
// En 10.6, ((y&7)<<6 | (x&7)<<3) et l'offset de cellule sortent de simples AND/decalages.
// bullet_tab, 1re moitie : 4 mots par decalage (HG HD BG BD)
//             2e moitie  : { routine*40, attribut sprite, 0, 0 } ; la routine depend des cellules couvertes
// Registres : a0 boulette, a1 carte, a2 table, a3 cellule, a4 entree, a5 px, a6 sprite libre, d6 nb sprites, d7 compteur
#include "gfx_data_asm.h"
    .text
    .align 2
    .equ LIM,    232*64
    .equ NEAR,   40*64
    .equ GRAZE,  24*64
    .equ GRZOFF, (NEAR-GRAZE)/2
    .equ C_NEAR, 32
    .equ HIT,    300
    .equ HITOFF, (GRAZE-HIT)/2
    .equ C_COUNT,4
    .equ C_PY,   8
    .equ C_HIT,  10
    .equ C_GRZ,  12
    .equ C_SAT,  18
    .equ C_SATI, 22
    .equ C_SATM, 24
    .equ C_OVER, 26
    .equ C_END,  28
    .equ C_RESD, 34
    .equ C_LASN, 36
    .equ C_DLIM, 38
    .equ C_DTAB, 40
    .equ C_DUSE, 84

    .globl bullets_run
bullets_run:                        // utilise la variable globale ctx
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    lea     ctx,%a4
    move.l  (%a4),%a0
    move.w  C_COUNT(%a4),%d7
    move.w  %d7,%d0
    mulu.w  #10,%d0
    lea     (%a0,%d0.l),%a1
    move.l  %a1,C_END(%a4)
    move.w  6(%a4),%a5
    move.l  14(%a4),%a1
    move.l  C_SAT(%a4),%a6
    move.w  C_SATI(%a4),%d6
    move.w  #LIM,%d4
    move.w  #0xFFC0,%d5
    lea     bullet_tab,%a2
    move.w  C_SATM(%a4),%d0
    sub.w   #14,%d0                 // reserve pour les boulettes rondes qui se chevauchent
    sub.w   C_RESD(%a4),%d0
    bpl.s   1f
    moveq   #0,%d0
1:  move.w  %d0,C_DLIM(%a4)
    dbra    %d7,.Lloop
.Ldone:
    move.l  %a6,ctx+C_SAT
    move.w  %d6,ctx+C_SATI
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts

.Lloop:
    movem.w (%a0)+,%d0-%d3
    add.w   %d2,%d0
    add.w   %d3,%d1
    cmp.w   %d4,%d0
    bcc     .Lkill
    cmp.w   %d4,%d1
    bcc     .Lkill
    movem.w %d0-%d1,-8(%a0)
    move.w  %d0,%d2
    sub.w   %a5,%d2
    cmp.w   #NEAR,%d2
    bcs     .Lnear
.Lfar:
    move.w  (%a0)+,%d3
    bmi     .Ldir                   // boulette orientee
    lsr.w   #3,%d0
    and.w   #0x38,%d0
    add.w   %d3,%d0
    move.w  %d1,%d3
    and.w   #0x1C0,%d3
    add.w   %d3,%d0
    lsr.w   #3,%d1
    and.w   %d5,%d1                 // ligne*64
    moveq   #0,%d2
    move.b  -10(%a0),%d2            // x>>8
    and.w   #0xFE,%d2               // colonne*2
    add.w   %d2,%d1
    lea     (%a1,%d1.w),%a3
.Ltile:
    lea     (%a2,%d0.w),%a4
    move.w  BTAB2(%a4),%d1
    jmp     .Lh(%pc,%d1.w)
    .balign 4
.Lh:
    .org .Lh+0
    tst.w   (%a3)
    bne.s   9f
    move.w  (%a4),(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+40
    tst.l   (%a3)
    bne.s   9f
    move.l  (%a4),(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+80
    tst.w   2(%a3)
    bne.s   9f
    move.w  2(%a4),2(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+120
    tst.w   (%a3)
    bne.s   9f
    tst.w   64(%a3)
    bne.s   9f
    move.w  (%a4),(%a3)
    move.w  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+160
    move.l  (%a3),%d0
    or.l    64(%a3),%d0
    bne.s   9f
    move.l  (%a4),(%a3)
    move.l  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+200
    tst.w   2(%a3)
    bne.s   9f
    tst.w   66(%a3)
    bne.s   9f
    move.w  2(%a4),2(%a3)
    move.w  6(%a4),66(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+240
    tst.w   64(%a3)
    bne.s   9f
    move.w  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+280
    tst.l   64(%a3)
    bne.s   9f
    move.l  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .org .Lh+320
    tst.w   66(%a3)
    bne.s   9f
    move.w  6(%a4),66(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
9:  bra     .Lconflict
    .balign 4
.Lfull:
    addq.w  #1,ctx+C_OVER
    jmp     .Lw(%pc,%d1.w)
    .balign 4
.Lw:
    .org .Lw+0
    move.w  (%a4),(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+40
    move.l  (%a4),(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+80
    move.w  2(%a4),2(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+120
    move.w  (%a4),(%a3)
    move.w  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+160
    move.l  (%a4),(%a3)
    move.l  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+200
    move.w  2(%a4),2(%a3)
    move.w  6(%a4),66(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+240
    move.w  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+280
    move.l  4(%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
    .org .Lw+320
    move.w  6(%a4),66(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone

// vrai conflit : la boulette part en sprite materiel s'il en reste, sinon elle ecrase
.Lconflict:
    cmp.w   ctx+C_SATM,%d6
    bcc     .Lfull
    addq.w  #1,%d6
    move.w  -8(%a0),%d0
    lsr.w   #6,%d0
    add.w   #120,%d0
    move.w  %d0,(%a6)+              // y
    move.w  %d6,(%a6)+              // taille 1x1, lien = suivant
    move.w  BTAB2+2(%a4),(%a6)+     // attribut precalcule
    move.w  -10(%a0),%d0
    lsr.w   #6,%d0
    add.w   #120,%d0
    move.w  %d0,(%a6)+              // x
    dbra    %d7,.Lloop
    bra     .Ldone

// boulette orientee (kunai, trait, dard, croix, etoile, laser) : dir_tab donne le sprite ; quand il n'en reste plus, la meme image est posee
// dans le plan A au pas de 4 pixels (laser : 8). Les lasers se servent d'abord : les autres leur laissent C_RESD sprites.
.Ldir:                              // d0 = x, d1 = y, d3 = type
    cmp.w   #0x8200,%d3
    bcc.s   .Lautre
.Lkun:
    cmp.w   ctx+C_DLIM,%d6
    bcc     .Lplan
    addq.w  #1,%d6
    move.w  #120,%d2
    lsr.w   #6,%d1
    add.w   %d2,%d1
    move.w  %d1,(%a6)+
    move.w  %d6,(%a6)+
1:  lea     dir_tab+32768,%a4
    move.w  (%a4,%d3.w),(%a6)+
    lsr.w   #6,%d0
    add.w   %d2,%d0
    move.w  %d0,(%a6)+
.Linv:
    dbra    %d7,.Lloop
    bra     .Ldone
.Lautre:
    cmp.w   #0x8480,%d3
    bcc.s   .Lkun                   // croix, etoile
    cmp.w   #0x8400,%d3
    bcc.s   .Linv                   // troncon intercalaire de laser : seulement dangereux
    addq.w  #1,ctx+C_LASN
    moveq   #14,%d2
    add.w   %d6,%d2
    cmp.w   ctx+C_SATM,%d2
    bcc     .Llplan
    addq.w  #1,%d6
    moveq   #116,%d2                // laser : sprite 16x16
    lsr.w   #6,%d1
    add.w   %d2,%d1
    move.w  %d1,(%a6)+
    move.w  %d6,%d1
    or.w    #0x0500,%d1
    move.w  %d1,(%a6)+
    bra.s   1b

.Lplan:
    move.w  %d3,%d2
    lsr.w   #5,%d2
    and.w   #0x3C,%d2               // famille*4
    lea     ctx+C_DTAB,%a3
    adda.w  %d2,%a3
    move.w  %d4,C_DUSE-C_DTAB(%a3)  // famille en service
    move.l  (%a3),%d2
    beq     .Lbloc                  // tuiles pas encore chargees
    move.l  %d2,%a4
    and.w   #0x7C,%d3
    lsl.w   #3,%d3                  // direction*32 octets
    move.w  #128,%d2
    add.w   %d2,%d0
    btst    #8,%d0
    beq.s   1f
    addq.w  #8,%d3
1:  add.w   %d2,%d1
    btst    #8,%d1
    beq.s   1f
    add.w   #16,%d3
1:  adda.w  %d3,%a4
    lsr.w   #3,%d1
    and.w   %d5,%d1
    lsr.w   #8,%d0
    and.w   #0xFE,%d0
    add.w   %d1,%d0
    lea     (%a1,%d0.w),%a3
.Lquatre:                           // jamais par-dessus une autre boulette
    move.l  (%a3),%d0
    or.l    64(%a3),%d0
    bne.s   .Lpris
    move.l  (%a4)+,(%a3)
    move.l  (%a4),64(%a3)
    dbra    %d7,.Lloop
    bra     .Ldone
.Lpris:
    move.w  (%a4)+,%d0
    beq.s   1f
    tst.w   (%a3)
    bne.s   1f
    move.w  %d0,(%a3)
1:  move.w  (%a4)+,%d0
    beq.s   1f
    tst.w   2(%a3)
    bne.s   1f
    move.w  %d0,2(%a3)
1:  move.w  (%a4)+,%d0
    beq.s   1f
    tst.w   64(%a3)
    bne.s   1f
    move.w  %d0,64(%a3)
1:  move.w  (%a4),%d0
    beq.s   1f
    tst.w   66(%a3)
    bne.s   1f
    move.w  %d0,66(%a3)
1:  dbra    %d7,.Lloop
    bra     .Ldone
.Lbloc:                             // une image ou deux, le temps du chargement : tuile entiere au pas de 8 pixels
    lea     dir_tab+32768,%a4
    adda.w  %d3,%a4
    add.w   #256,%d1
    lsr.w   #3,%d1
    and.w   %d5,%d1
    add.w   #256,%d0
    lsr.w   #8,%d0
    and.w   #0xFE,%d0
    add.w   %d1,%d0
    move.w  (%a4),(%a1,%d0.w)
    dbra    %d7,.Lloop
    bra     .Ldone
.Llplan:
    lsr.w   #3,%d1
    and.w   %d5,%d1
    lsr.w   #8,%d0
    and.w   #0xFE,%d0
    add.w   %d1,%d0
    lea     (%a1,%d0.w),%a3
    and.w   #0x1FC,%d3
    add.w   %d3,%d3
    lea     las_map,%a4
    adda.w  %d3,%a4
    bra     .Lquatre

// suppression : la derniere boulette prend la place
.Lkill:
    subq.l  #8,%a0
    move.l  ctx+C_END,%a3
    lea     -10(%a3),%a3
    move.l  %a3,ctx+C_END
    move.l  %a0,%a4
    move.l  (%a3)+,(%a4)+
    move.l  (%a3)+,(%a4)+
    move.w  (%a3),(%a4)
    subq.w  #1,ctx+C_COUNT
    dbra    %d7,.Lloop
    bra     .Ldone

.Lnear:
    move.w  %d1,%d3
    sub.w   ctx+C_PY,%d3
    cmp.w   #NEAR,%d3
    bcc     .Lfar
    move.w  %d4,ctx+C_NEAR          // alerte (valeur non nulle)
    sub.w   #GRZOFF,%d2
    cmp.w   #GRAZE,%d2
    bcc     .Lfar
    sub.w   #GRZOFF,%d3
    cmp.w   #GRAZE,%d3
    bcc     .Lfar
    sub.w   #HITOFF,%d2
    cmp.w   #HIT,%d2
    bcc     1f
    sub.w   #HITOFF,%d3
    cmp.w   #HIT,%d3
    bcc     1f
    addq.w  #1,ctx+C_HIT
1:  bset    #0,-3(%a0)
    bne     .Lfar
    addq.w  #1,ctx+C_GRZ
    bra     .Lfar

// efface 30 lignes de 32 cellules (1920 octets)
    .globl map_clear
map_clear:
    move.l  4(%sp),%a0
    lea     1920(%a0),%a0
    movem.l %d2-%d7/%a2-%a6,-(%sp)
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
    move.l  %d0,%a4
    move.l  %d0,%a5
    moveq   #39,%d7
1:  movem.l %d0-%d6/%a1-%a5,-(%a0)
    dbra    %d7,1b
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts
