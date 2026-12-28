// Moteur de boulettes v2 : deplacement + collision + graze + rendu tilemap, en une seule passe.
// En 10.6, ((y&7)<<6 | (x&7)<<3) et l'offset de cellule sortent de simples AND/decalages.
// bullet_tab, 1re moitie : 4 mots par decalage (HG HD BG BD)
//             2e moitie  : { routine*40, attribut sprite, 0, 0 } ; la routine depend des cellules couvertes
// Registres : a0 boulette, a1 carte, a2 table, a3 cellule, a4 entree, a5 xy_tab, a6 sprite libre, d6 px, d7 compteur (mot haut : nb de sprites, lu apres un swap)
// xy_tab : pour chaque pixel v (pas de 64 octets, donc position 10.6 & 0xFFC0) : { decalage dans la cellule, colonne*2 }, { idem en y, ligne*64 },
//   puis pour une image centree 2 pixels plus loin, au pas de 4 : { demi-cellule*8, colonne*2 }, { demi-cellule*16, ligne*64 }, puis v+120 et v+116 (coordonnees de sprite)
// Compile deux fois : avec EXTRA_LOOP (bullets_extra.s), boucle utilisee partout, qui evite de cacher des boulettes ; sans, celle de la v1.3.1, gardee en reserve (choix dans runBullets)
#include "gfx_data_asm.h"
    .text
    .align 2
    .equ LIM,    232*64
#ifndef EXTRA_LOOP
    .equ NEAR,   40*64
#else /* EXTRA_LOOP */
    .equ NEAR,   64*64              // boite de priorite : 32 pixels de chaque cote du joueur
    .equ ALERT,  40*64
    .equ ALOFF,  (NEAR-ALERT)/2
#endif /* EXTRA_LOOP */
    .equ GRAZE,  24*64
#ifndef EXTRA_LOOP
    .equ GRZOFF, (NEAR-GRAZE)/2
#else /* EXTRA_LOOP */
    .equ GRZOFF, (ALERT-GRAZE)/2
#endif /* EXTRA_LOOP */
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
#ifdef EXTRA_LOOP
    .equ C_NEED, 128
    .equ C_RES,  130
    .equ C_FLIP, 132
    .equ C_BOMB, 134
    .equ C_PRIO, 136
    .equ C_SATP, 138
#endif /* EXTRA_LOOP */

#ifdef EXTRA_LOOP
#define bullets_run bullets_run_extra
#endif
    .globl bullets_run
bullets_run:                        // utilise la variable globale ctx
    movem.l %d2-%d7/%a2-%a6,-(%sp)
    lea     ctx,%a4
    move.l  (%a4),%a0
    move.w  C_SATI(%a4),%d7
    swap    %d7
    move.w  C_COUNT(%a4),%d7
    move.w  %d7,%d0
    mulu.w  #10,%d0
    lea     (%a0,%d0.l),%a1
    move.l  %a1,C_END(%a4)
    move.w  6(%a4),%d6
    lea     xy_tab,%a5
    move.l  14(%a4),%a1
    move.l  C_SAT(%a4),%a6
#ifdef EXTRA_LOOP
    move.w  C_FLIP(%a4),%d4         // mot haut : bit 31, plus de sprite pour les kunais qui en chevauchent un autre ; sans sprite, la nouvelle boulette recouvre l'ancienne : bit 30 kunais, bit 29 rondes
    swap    %d4
#endif /* EXTRA_LOOP */
    move.w  #LIM,%d4
    move.l  #0xFFC0,%d5             // mot haut : familles de kunais posees dans le plan A (bits 24 a 27 de ktab), rendu a la fin
    lea     bullet_tab,%a2
    move.w  C_SATM(%a4),%d0
#ifndef EXTRA_LOOP
    sub.w   #14,%d0                 // reserve pour les boulettes rondes qui se chevauchent
#else /* EXTRA_LOOP */
    sub.w   C_RES(%a4),%d0          // reserve pour les boulettes qui se chevauchent (voir runBullets)
#endif /* EXTRA_LOOP */
    sub.w   C_RESD(%a4),%d0
    bpl.s   1f
    moveq   #0,%d0
1:  move.w  %d0,C_DLIM(%a4)
    dbra    %d7,.Lloop
.Ldone:
    move.l  %a6,ctx+C_SAT
    swap    %d7
    move.w  %d7,ctx+C_SATI
    lea     ctx+C_DUSE,%a0          // familles en service
    .irp k,0,1,2,3
    btst    #24+\k,%d5
    beq.s   1f
    move.w  %d4,4*\k(%a0)
1:
    .endr
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts

.Lk:bra     .Lkill                  // relais : branchements courts dans la boucle
.Ln:bra     .Lnear
.Ld:bra     .Ldir
.Lloop:
    movem.w (%a0)+,%d0-%d3
    add.w   %d2,%d0
    add.w   %d3,%d1
    cmp.w   %d4,%d0
    bcc.s   .Lk
    cmp.w   %d4,%d1
    bcc.s   .Lk
    movem.w %d0-%d1,-8(%a0)
    move.w  %d0,%d2
    sub.w   %d6,%d2
    cmp.w   #NEAR,%d2
    bcs.s   .Ln
.Lfar:
    move.w  (%a0)+,%d3
    bmi.s   .Ld                     // boulette orientee
    and.w   %d5,%d0
    move.l  (%a5,%d0.w),%d0
    and.w   %d5,%d1
    add.l   4(%a5,%d1.w),%d0        // decalage dans la cellule : adresse de la cellule
    lea     (%a1,%d0.w),%a3
    swap    %d0
    add.w   %d3,%d0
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
    move.l  (%a4)+,(%a3)
    move.l  (%a4),64(%a3)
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
    swap    %d7
    addq.w  #1,ctx+C_OVER
#ifdef EXTRA_LOOP
    btst    #29,%d4                 // une image sur deux, c'est l'autre boulette qui reste entiere
    beq     .Lpris
#endif /* EXTRA_LOOP */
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

#ifndef EXTRA_LOOP
// vrai conflit : la boulette part en sprite materiel s'il en reste, sinon elle ecrase
#else /* EXTRA_LOOP */
// vrai conflit : la boulette part en sprite materiel s'il en reste, sinon elle ecrase, une image sur deux
#endif /* EXTRA_LOOP */
.Lconflict:
    swap    %d7
    cmp.w   ctx+C_SATM,%d7
    bcc     .Lfull
#ifdef EXTRA_LOOP
    addq.w  #1,ctx+C_NEED
#endif /* EXTRA_LOOP */
    addq.w  #1,%d7
    move.w  -8(%a0),%d0
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+    // y
    move.w  %d7,(%a6)+              // taille 1x1, lien = suivant
    swap    %d7
    move.w  BTAB2+2(%a4),(%a6)+     // attribut precalcule
    move.w  -10(%a0),%d0
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+    // x
    dbra    %d7,.Lloop
    bra     .Ldone

// boulette orientee (kunai, trait, dard, croix, etoile, laser) : dir_tab donne le sprite ; quand il n'en reste plus, la meme image est posee
// dans le plan A au pas de 4 pixels (laser : 8). Les lasers se servent d'abord : les autres leur laissent C_RESD sprites.
.Ldir:                              // d0 = x, d1 = y, d3 = type
    cmp.w   #0x8200,%d3
    bcc.s   .Lautre
.Lkun:
    swap    %d7
    cmp.w   ctx+C_DLIM,%d7
    bcc     .Lplan
    addq.w  #1,%d7
    and.w   %d5,%d1
    move.w  16(%a5,%d1.w),(%a6)+
    move.w  %d7,(%a6)+
    swap    %d7
    lea     dir_tab+32768,%a4
    move.w  (%a4,%d3.w),(%a6)+
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+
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
    swap    %d7
    add.w   %d7,%d2
    cmp.w   ctx+C_SATM,%d2
    bcc     .Llplan
    addq.w  #1,%d7
    and.w   %d5,%d1                 // laser : sprite 16x16
    move.w  18(%a5,%d1.w),(%a6)+
    move.w  %d7,%d1
    or.w    #0x0500,%d1
    move.w  %d1,(%a6)+
    swap    %d7
    lea     dir_tab+32768,%a4
    move.w  (%a4,%d3.w),(%a6)+
    and.w   %d5,%d0
    move.w  18(%a5,%d0.w),(%a6)+
    dbra    %d7,.Lloop
    bra     .Ldone

.Lplan:
    swap    %d7
    bra     .Mdeb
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

// Plus de sprite pour les kunais, croix et etoiles (le compte ne fait que monter) : boucle a part, droit vers le plan A. a2 = ktab+32768 ; tout le reste repart dans la boucle ordinaire
// ktab, par type : bit 31 = tuiles chargees, bits 24 a 27 = famille, puis l'adresse des quatre cases (l'octet haut est ignore par le 68000)
.Mn:move.w  %d1,%d3
    sub.w   ctx+C_PY,%d3
    cmp.w   #NEAR,%d3
    bcc.s   .Mfar
    lea     bullet_tab,%a2
    bra     .Lnear
.Mk:lea     bullet_tab,%a2
    bra     .Lkill
.Mautre:
    cmp.w   #0x8480,%d3             // croix, etoile ; sinon ronde ou laser
    bcc.s   .Mpose
    lea     bullet_tab,%a2
    subq.l  #2,%a0
    bra     .Lfar
.Mbloc:
    clr.w   %d2
    or.l    %d2,%d5
    lea     bullet_tab,%a2
    bra     .Lbloc
.Mdeb:
    lea     ktab+32768,%a2
    bra.s   .Mpose
.Mloop:
    movem.w (%a0)+,%d0-%d3
    add.w   %d2,%d0
    add.w   %d3,%d1
    cmp.w   %d4,%d0
    bcc.s   .Mk
    cmp.w   %d4,%d1
    bcc.s   .Mk
    movem.w %d0-%d1,-8(%a0)
    move.w  %d0,%d2
    sub.w   %d6,%d2
    cmp.w   #NEAR,%d2
    bcs.s   .Mn
.Mfar:
    move.w  (%a0)+,%d3
    cmp.w   #0x8200,%d3
    bge.s   .Mautre                 // compare signe
.Mpose:
    move.l  (%a2,%d3.w),%d2
    bpl.s   .Mbloc
    move.l  %d2,%a4
    clr.w   %d2
    or.l    %d2,%d5
    and.w   %d5,%d0
    move.l  8(%a5,%d0.w),%d0
    and.w   %d5,%d1
    add.l   12(%a5,%d1.w),%d0
    lea     (%a1,%d0.w),%a3
    swap    %d0
    adda.w  %d0,%a4
    move.l  (%a3),%d0
    or.l    64(%a3),%d0
    bne.s   .Mpris
    move.l  (%a4)+,(%a3)
    move.l  (%a4),64(%a3)
    dbra    %d7,.Mloop
    bra     .Ldone
#ifndef EXTRA_LOOP
.Mpris:
#else /* EXTRA_LOOP */
.Mpris:                             // cases et images ont toutes le bit de priorite (sauf le decor d'une bombe) : deux ET suffisent pour voir un chevauchement
    tst.l   %d4
    bmi   .Mplein
    move.l  (%a3),%d0
    and.l   (%a4),%d0
    move.l  64(%a3),%d1
    and.l   4(%a4),%d1
    or.l    %d1,%d0
    and.l   #0x80008000,%d0
    bne.s   .Mconf
    tst.w   ctx+C_BOMB
    bne.s   .Mlibre
    move.l  (%a4)+,%d0              // cases disjointes : simple reunion
    or.l    %d0,(%a3)
    move.l  (%a4),%d0
    or.l    %d0,64(%a3)
    dbra    %d7,.Mloop
    bra     .Ldone
.Mlibre:                            // seulement les cases libres
#endif /* EXTRA_LOOP */
    .irp o,0,2,64,66
    move.w  (%a4)+,%d0
    beq.s   1f
    tst.w   \o(%a3)
    bne.s   1f
    move.w  %d0,\o(%a3)
1:
    .endr
    dbra    %d7,.Mloop
    bra     .Ldone
#ifdef EXTRA_LOOP
.Mconf:                             // vrai conflit : un sprite de la reserve, comme les rondes
    swap    %d7
    cmp.w   ctx+C_SATM,%d7
    bcc.s   .Mfini
    addq.w  #1,ctx+C_NEED
    addq.w  #1,%d7
    move.w  -8(%a0),%d0
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+
    move.w  %d7,(%a6)+
    swap    %d7
    lea     dir_tab+32768,%a4
    move.w  (%a4,%d3.w),(%a6)+
    move.w  -10(%a0),%d0
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+
    dbra    %d7,.Mloop
    bra     .Ldone
.Mfini:
    swap    %d7
    bset    #31,%d4
.Mplein:                            // plus rien : une image sur deux chacune
    btst    #30,%d4
    beq   .Mlibre
    .irp o,0,2,64,66
    move.w  (%a4)+,%d0
    beq.s   1f
    move.w  %d0,\o(%a3)
1:
    .endr
    dbra    %d7,.Mloop
    bra     .Ldone
#endif /* EXTRA_LOOP */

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
    swap    %d7
    and.w   %d5,%d0
    move.l  (%a5,%d0.w),%d0
    and.w   %d5,%d1
    add.l   4(%a5,%d1.w),%d0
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
#ifdef EXTRA_LOOP
    sub.w   #ALOFF,%d2
    cmp.w   #ALERT,%d2
    bcc     .Lprio
    sub.w   #ALOFF,%d3
    cmp.w   #ALERT,%d3
    bcc     .Lprio
#endif /* EXTRA_LOOP */
    move.w  %d4,ctx+C_NEAR          // alerte (valeur non nulle)
    sub.w   #GRZOFF,%d2
    cmp.w   #GRAZE,%d2
#ifndef EXTRA_LOOP
    bcc     .Lfar
#else /* EXTRA_LOOP */
    bcc     .Lprio
#endif /* EXTRA_LOOP */
    sub.w   #GRZOFF,%d3
    cmp.w   #GRAZE,%d3
#ifndef EXTRA_LOOP
    bcc     .Lfar
#else /* EXTRA_LOOP */
    bcc     .Lprio
#endif /* EXTRA_LOOP */
    sub.w   #HITOFF,%d2
    cmp.w   #HIT,%d2
    bcc     1f
    sub.w   #HITOFF,%d3
    cmp.w   #HIT,%d3
    bcc     1f
    addq.w  #1,ctx+C_HIT
1:  bset    #0,-3(%a0)
#ifndef EXTRA_LOOP
    bne     .Lfar
#else /* EXTRA_LOOP */
    bne     .Lprio
#endif /* EXTRA_LOOP */
    addq.w  #1,ctx+C_GRZ
#ifdef EXTRA_LOOP
    bra     .Lprio

// boulette proche du joueur : sprite d'office, avec quelques places que les autres ne prennent pas
.Lprio:
    tst.w   ctx+C_SATP
    beq     .Lfar
    move.w  (%a0),%d3
    bpl.s   1f
    cmp.w   #0x8200,%d3
    bcs.s   1f
    cmp.w   #0x8480,%d3
    bcs     .Lfar                   // laser
1:  addq.w  #1,ctx+C_PRIO
    swap    %d7
    cmp.w   ctx+C_SATP,%d7
    bcc.s   3f
    addq.w  #1,%d7
    addq.l  #2,%a0
    and.w   %d5,%d1
    move.w  16(%a5,%d1.w),(%a6)+
    move.w  %d7,(%a6)+
    swap    %d7
    tst.w   %d3
    bmi.s   2f
    lea     (%a2,%d3.w),%a4         // ronde : l'attribut est le meme pour tous les decalages
    move.w  BTAB2+2(%a4),(%a6)+
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+
    dbra    %d7,.Lloop
    bra     .Ldone
2:  lea     dir_tab+32768,%a4
    move.w  (%a4,%d3.w),(%a6)+
    and.w   %d5,%d0
    move.w  16(%a5,%d0.w),(%a6)+
    dbra    %d7,.Lloop
    bra     .Ldone
3:  swap    %d7
#endif /* EXTRA_LOOP */
    bra     .Lfar

#ifndef EXTRA_LOOP                  // le reste n'existe qu'une fois
// u32 young_fast(Bullet* b, Young* q, u32 n) : une boulette sur deux en descendant, tant que rien de special n'arrive.
// Rend 0, ou le nombre restant, celle qui arrete comprise ; mot haut = 1 : deja avancee, elle sort de l'ecran
    .globl young_fast
young_fast:
    move.l  4(%sp),%a0
    move.l  8(%sp),%a1
    move.l  12(%sp),%d0
    movem.l %d2-%d7/%a2,-(%sp)
    move.w  %d0,%d6
    subq.w  #1,%d6
    moveq   #1,%d7
    move.w  #LIM,%a2
1:  move.b  8(%a1),%d0
    subq.b  #2,%d0
    bls.w   7f                      // vitesse finale atteinte
    move.b  9(%a1),%d1
    beq.s   4f
    cmp.b   #2,%d1
    beq.s   3f                      // rebond
    move.b  %d0,8(%a1)
    movem.w (%a1),%d2-%d5
    sub.w   %d4,%d2
    sub.w   %d5,%d3
    movem.w %d2-%d3,(%a1)
    movem.w (%a0),%d0-%d1/%d4
    asr.w   #4,%d2
    asr.w   #4,%d3
    and.w   #-2,%d2
    and.w   %d7,%d4
    or.w    %d4,%d2
    movem.w %d2-%d3,4(%a0)
2:  add.w   %d2,%d2
    add.w   %d2,%d0
    cmp.w   %a2,%d0
    bcc.s   6f
    add.w   %d3,%d3
    add.w   %d3,%d1
    cmp.w   %a2,%d1
    bcc.s   6f
    lea     -20(%a0),%a0
    lea     -24(%a1),%a1
    dbra    %d6,1b
    moveq   #0,%d0
    bra.s   8f
4:  move.b  %d0,8(%a1)              // ralentissement au depart : une fois sur deux
    move.w  %d0,%d5
    movem.w (%a0),%d0-%d3
    btst    #1,%d5
    bne.s   2b
    sub.w   4(%a1),%d2
    sub.w   6(%a1),%d3
    movem.w %d2-%d3,4(%a0)
    bra.s   2b
3:  movem.w (%a0),%d2-%d5           // rebondira : droit devant, tant qu'aucun bord n'est a deux pas (memes limites que dans youngUpdate)
    add.w   %d4,%d4
    add.w   %d4,%d2
    sub.w   #4*64,%d2
    cmp.w   #224*64,%d2
    bcc.s   7f
    add.w   %d5,%d5
    add.w   %d5,%d3
    sub.w   #4*64,%d3
    cmp.w   #228*64,%d3
    bcc.s   7f
    move.b  %d0,8(%a1)
    lea     -20(%a0),%a0
    lea     -24(%a1),%a1
    dbra    %d6,1b
    moveq   #0,%d0
    bra.s   8f
6:  moveq   #1,%d0
    bra.s   9f
7:  moveq   #0,%d0
9:  swap    %d0
    addq.w  #1,%d6
    move.w  %d6,%d0
8:  movem.l (%sp)+,%d2-%d7/%a2
    rts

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
    .rept 40
    movem.l %d0-%d6/%a1-%a5,-(%a0)
    .endr
    movem.l (%sp)+,%d2-%d7/%a2-%a6
    rts

    .section .rodata.xy_tab,"a"
    .align 2
    .globl xy_tab
xy_tab:
    .set v,0
    .rept 232
    .word (v&7)*8, (v>>3)*2, (v&7)*64, (v>>3)*64
    .word ((v+2)>>2&1)*8, ((v+2)>>3)*2, ((v+2)>>2&1)*16, ((v+2)>>3)*64, v+120, v+116
    .space 44
    .set v,v+1
    .endr

// points des cercles : colonne ou ligne d'ecran -> decalage de la case dans la carte, et retournement de la tuile (bits 11 et 12)
    .globl cx_tab
    .globl cy_tab
cx_tab:
    .set v,0
    .rept 224
    .word (v>>3)*2 | (v&4)<<9
    .set v,v+1
    .endr
cy_tab:
    .set v,0
    .rept 224
    .word (v&0xF8)<<3 | (v&4)<<10
    .set v,v+1
    .endr
#endif
