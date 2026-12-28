// MDT5 - adaptation Megadrive de Touhou 5, niveaux 1 a 6, Extra et fins du jeu (SGDK 2.11)
// Le script du niveau, les ennemis, les mini-boss, Sara, Louise, Alice, Mai et Yuki, Yumeko, Shinki suivent la logique d'origine en unites PC-98
// (1/16 de pixel, terrain 384x368) ; seul l'affichage et les boulettes sont convertis, a l'echelle 7/12.
#include <genesis.h>
#include "bullets.h"
#include "gfx_data.h"
#include "music.h"
#include "lang.h"

#define VR_A    0xC000
#define VR_WIN  0xD000
#define VR_B    0xE000
#define VR_B2   0xA000                          // plan B des bombes (tuiles 1280-1343)
#define PF      224                 // zone de jeu 224x224, HUD a droite
#define sgn(v) (((v) > 0) - ((v) < 0))
#define TA(pal,t) (((pal) << 13) | (t))
#define SZ(w,h) ((((w) - 1) << 2) | ((h) - 1))
enum { GREEN, RED, BLUE, PALE };
enum { SMALL, ROUND, RING };
// boulettes orientees (kunai, traits, dards) : sprites 8x8 ; type = 0x8000 | famille << 7 | direction << 2, position dans dir_tab
enum { D_BLUE, D_GREEN, V_RED, V_BLUE, LASER, UNSEEN = 8, CROSS, STAR5 };         // LASER + palette : troncon de laser
#define DIRK(k) (0x8000 | ((k) << 7))
#define KIND(shape,pal) ((((shape) << 2) | (pal)) << 9)   // offset (octets) dans bullet_tab
#define SP(p) ((s16)((p) * 16))                           // pixels PC-98 -> unites PC-98
// multiplication 16x16 -> 32 en une instruction : GCC appelait sinon __mulsi3 (32 bits), bien plus lent
static inline s32 mul16(s16 a, s16 b) { s32 q = a; __asm__("muls.w %1,%0" : "+d"(q) : "dmi"(b) : "cc"); return q; }
#define PX(v) ((s16)(mul16(v, 2389) >> 16))            // unites PC-98 -> pixels MD (x7/192)
#define T106(v) ((s16)(mul16(v, 597) >> 8))            // unites PC-98 -> 10.6 MD (x7/3)

#define BTN_SHOT BUTTON_B                       // commandes : tir et valider
#define BTN_SLOW BUTTON_A                       // deplacement lent, dialogues acceleres, revenir
#define BTN_BOMB BUTTON_C                       // bombe, revenir
#define BTN_OK   (BUTTON_START | BTN_SHOT)
#define BTN_NO   (BTN_SLOW | BTN_BOMB)
typedef struct Shot { u16 x, y; s16 vx, vy; u16 attr; u8 dmg, type, age, ang; u16 pad; struct Shot* next; } Shot;    // 10.6, position + 4 px ; type : voir gen/shots.py ; y = 0x8000 : consomme (disposition connue de shots.s)
void shots_move(Shot* s, Shot** row, u16* count);
void shots_half(Shot* s, Shot** row, u16* count, u32 odd);
u32 shots_draw(Shot* s, u32 n, VDPSprite* sat, u32 index, u32 stride);
typedef struct { s16 x, y, vx, vy; u8 type, on; } Item;       // 1/16 px PC-98 ; on = 2 : attire vers le joueur
typedef struct { s16 x, y; u8 t, on; } Boom;
enum { I_POWER, I_POINT, I_DREAM, I_BIGPOWER, I_BOMB, I_1UP, I_FULLPOWER };      // memes numeros que TH05
enum { REIMU, MARISA, MIMA, YUUKA };
typedef struct {            // modele de tir PC-98
    u8 spawn, group, angle, speed, pat, spread, dspread, stack, dstack; s16 ox, oy;
} Tmpl;
typedef struct {            // ennemi, unites PC-98
    u8 on, age, script, frame, loop, angle, dangle, speed, pat, cels, cframes, clip, item, sub, left, damageable, kills, autofire, afcur, afint, special, cel, celF, run;
    s16 mx, my; u16 ip; s16 x, y, vx, vy, hp; u16 score; Tmpl t; const u8* base; u8 dur, len;      // base : debut de son script ; run, dur, len : instruction en cours, voir enemies.s, qui connait cette disposition
} Enemy;

#define NE 32
#define NS 64
#define NI 40
#define NB 16
#define NY 240                      // boulettes "jeunes", en deceleration ; NYD : limite pour le ralentissement ordinaire
#define NYD 96
#define FIXV 0x40                                // vitesse independante de playperf
static u16 maxB = MAX_BULLETS;                   // TH05 : 180 petites et 220 grandes au plus. Hard et Lunatic : 240 en tout, pour rester jouable
static Bullet bullets[MAX_BULLETS + 1], young[NY + 1];
typedef struct { s16 vx, vy, dx, dy; u8 t, turn, a, speed; } Young;   // turn : 1 = s'arrete puis repart dans la direction a, a la vitesse speed ; 5 = pareil, vers le joueur ; 3 = accelere ; 2 = rebondit une fois (cotes, haut) ; 7 et 9 = deux virages de +90 ou -90 degres
static Young yg[NY]; static u16 ny;
static u16 mapbuf[2][2 + 30 * 32 + 2] __attribute__((aligned(4))); static u16* mapP = mapbuf[0];      // deux cartes et deux listes de sprites : voir endPlay
static VDPSprite spBuf2[SAT_MAX_SIZE + 16]; static VDPSprite* spBuf = vdpSpriteCache;
static void hard(void);
enum { P_LOAD = 1, P_SHOW, P_BACK, P_END, P_DONE };
static u8 fxOk;                                 // tuiles d'effets a leur place, voir fxLoad
static u8 pic, picStep, toneLock; static u16 pubB = VR_B, bbN; static const u32* bbT;       // illustration de bombe ; tuiles du decor de boss en cours, a rendre ensuite
static void picOff(void);
#define MAPROW0 (mapP + 2)                    // ligne de garde ; lignes visibles 1..28
BulletCtx ctx;
static Enemy en[NE]; static Shot shots[NS]; static Item items[NI]; static Boom booms[NB];
static u16 enHi, itHi, bmHi, trOn, starOn;     // rien de vivant a partir de cet indice (trOn, starOn : tableau peut-etre occupe) : evite de parcourir des tableaux vides
u16 lives;
static u16 lastV;
static s16 px, py; static u16 bombs, bombT, graze, frame, shotPhase;
u16 startStage;                                 // niveau de depart, choisi au menu
u16 inv, power, stageT, testJump;               // testJump : ecrit par le script de test (1 = mini-boss, 2 = boss)
#define POWER_MAX 128
#define DREAM_MAX 128
typedef struct { const char *name; u16 speed, bombT, bombPull, bombInv, bombClear, bombDmg; } Chara;   // speed : 1/16 px par image ; bombes : durees et degats (par 4 images) de TH05
static const Chara charas[4] = {
    {"REIMU",  33, 160, 128, 192, 192, 3},
    {"MARISA", 37,  96,  80, 160, 128, 4},
    {"MIMA",   42,  80,  64, 144,  96, 15},
    {"YUUKA",  33, 192, 160, 224, 192, 3},
};
u16 chr, dream, points; static u16 points0, graze0;          // compteurs au debut du niveau
static u16 others, over, quitG, flash, kills, moveCel; u16 triche;      // triche : invincible (haut haut bas bas gauche droite gauche droite au menu principal)
static u32 score; static u16 joy, joyOld;
#define CONTINUES 3
#define EXTRA 6                                 // niveau Extra : partie a part, sans continue
u16 contN;                                      // continues utilises (dernier chiffre du score, comme dans TH05)
static struct { u16 miss, bombs, gone, killed, spawned, got, pts, ptsMax; u32 frames, slow, best, stage[N_STAGES]; u16 std; } res;      // statistiques pour le bilan final
volatile u16 dbg[8];                            // charge, boulettes, sprites, conflits, image, images perdues, -, phase

// ------------------------------------------------------------------ outils
static VDPSprite* sp; static u16 spi;
static inline void spr(s16 x, s16 y, u16 size, u16 attr) {
    if (spi >= 80) return;
    if (y <= -48 || y >= 224 || x <= -32 || x >= PF + 8) return;
    spi++; sp->y = y + 128; ((u16*)sp)[1] = (size << 8) | spi; sp->attribut = attr; sp->x = x + 128; sp++;
}
// Bruitages d'origine : un seul a la fois, memes priorites et durees de priorite que TH05 (numeros de MIKO.EFC)
enum { SE_SHOT = 1, SE_MISS, SE_KILL, SE_HIT, SE_LASER, SE_LASER_ON, SE_EXTEND, SE_CHARGE, SE_PULSE, SE_CLANK, SE_ITEM, SE_BIG, SE_BOMB, SE_BLAST = 15 };
static const u8 sePrio[17] = {0, 0, 32, 16, 2, 18, 18, 64, 16, 17, 2, 18, 32, 32, 32, 32, 0}, seLen[17] = {0, 0, 36, 16, 4, 16, 8, 48, 80, 17, 4, 11, 80, 80, 80, 32, 0};
#define W(n) {sfx_se##n, sizeof(sfx_se##n)}
static const struct { const u8* s; u32 len; } seTab[16] = {{0, 0}, W(01), W(02), W(03), W(04), W(05), W(06), W(07), W(08), W(09), W(10), W(11), W(12), W(13), {0, 0}, W(15)};
#undef W
static u8 optSlow, slowOn;                      // Slow Mode de TH05 : option du menu, et son effet dans la partie en cours (jamais pendant l'Extra)
static u8 seCur, seF, optSe = 1, optMus = 1;            // reglages du menu
extern vu16 VBlankProcess; bool XGM2_doVBlankFadeProcess(void);
static void mForce(const u8* m) { hard(); VBlankProcess &= ~PROCESS_XGM2_FADE_TASK;      /* un fondu encore en cours couperait ce morceau */ XGM2_load(musiques + musPack[m[0]]); XGM2_playTrack(m[1]); }      // m : case de musTab
static void mPlay(const u8* m) { if (optMus) mForce(m); }
u16 seCount[16];                                // nombre de lectures, pour les tests
static void se(u8 n) {
    if (n > 15 || !seTab[n].s || !optSe) return;
    if (!seCur) seCur = n; else if (sePrio[seCur] <= sePrio[n]) { seCur = n; seF = 0; }
}
static void seUpdate(void) {                    // une fois par image
    if (!seCur) return;
    if (!seF) { XGM2_playPCMEx(seTab[seCur].s, seTab[seCur].len, SOUND_PCM_CH3, 15, FALSE, FALSE); seCount[seCur]++; }
    if (seLen[seCur] < ++seF) { seF = 0; seCur = 0; }
}
static void seForce(u8 n) { seCur = 0; seF = 0; se(n); seUpdate(); }
static const u8 atn[33] = {0,1,3,4,5,6,8,9,10,11,12,13,15,16,17,18,19,20,21,22,23,24,25,25,26,27,28,29,29,30,31,31,32};
static u8 angleTo(s16 dx, s16 dy) {
    u16 ax = abs(dx), ay = abs(dy); u8 a;
    if (!(ax | ay)) return 64;
    if (ax >= ay) a = atn[divu((u32)ay << 5, ax)]; else a = 64 - atn[divu((u32)ax << 5, ay)];
    if (dx < 0) a = 128 - a;
    if (dy < 0) a = -a;
    return a;
}
static u8 aim(s16 x, s16 y) { return angleTo((px << 6) - x, (py << 6) - y); }
static u8 rnd(void) { return random() >> 3; }

// ------------------------------------------------------------------ boulettes (groupes de tir de TH05)
#define BST_NO_DECEL 0x10
extern volatile u16 stageN;
static bool exSet;                              // images de boulettes d'Alice (Extra) : l'original ne les charge qu'a son arrivee
static u16 pellet = KIND(SMALL, PALE);            // petites boulettes
enum { BG_SINGLE = 0, BG_SPREAD = 2, BG_RING = 4, BG_STACK = 6, BG_SPREAD_STACK = 8, BG_RING_STACK = 10, BG_RANDOM = 12, BG_RANDOM_SPEED = 13, BG_FORCESINGLE = 14, BG_AIMED = 1 };
static inline u16 dirKind(u16 kind, u8 a) { return (kind & 0x8400) == 0x8000 ? (kind & 0xFF80) | (((u8)(a + 3) >> 3) << 2) : kind; }      // choisit l'image selon l'angle, comme bullet_patnum_for_angle() ; croix et etoile (bit 10) n'ont pas d'orientation
static u16 kindOf(u8 p) {                       // numero d'image de TH05 -> forme et couleur
    if (!p) return pellet;
    if (p >= 52) return p < 68 ? DIRK(D_BLUE) : p < 84 ? DIRK(D_GREEN) : p < 116 ? DIRK(V_RED) : DIRK(V_BLUE);
    static const u16 K[8] = {KIND(ROUND, BLUE), KIND(RING, BLUE), KIND(SMALL, BLUE), DIRK(CROSS), KIND(ROUND, RED), KIND(RING, RED), KIND(SMALL, RED), DIRK(STAR5)};
    if (exSet) { if (p == 46) return KIND(ROUND, PALE); if (p == 47) return KIND(ROUND, GREEN); }
    return K[(p - 44) & 7];
}
// Nuages d'apparition de TH05 (spawn 2 ou 0x12 : vers l'avant ; 3 ou 0x13 : en arriere). Les boulettes sont calculees au tir mais attendent 17 images, sans collision ni frolement ; elles arrivent
// avancees de 6 pas (un pas entier puis 15 tiers) ou reculees de 3 (8 en arriere). Un seul nuage dessine par tir au lieu d'un par boulette. Tout attend le meme temps : deux files tournantes suffisent
#define NF 200
#define NCG 40
typedef struct { Bullet b; u16 k; Young q; } Fog;        // k : 0 vitesse fixe, 1 ralentit au depart, 2 mouvement special
typedef struct { u8 age, n, col, hide; s16 x, y, dx, dy; } Cloud;      // col : 0 petite boulette, 1 bleu, 2 rouge ; 10.6
static Fog fog[NF]; static u16 fogR, fogW, fogN; static Cloud cg[NCG]; static u16 cgR, cgN; static Cloud* fogG; static s16 fogAdv;
#define NBUL (ctx.count + ny + fogN)
// Boulettes effacees (bombe, changement de phase) : comme TH05, elles continuent sur leur lancee et se dissolvent en 16 images. Elles restent dans leur tableau, libre tant que clearT dure ; dessin dans le plan A, au pas de 8 pixels
static u16 clearT; static u16 decN, decT;
static __attribute__((noinline)) void decStart(void) {
    decN = ctx.count; decT = 16;
    for (u16 i = 0; i < ny && decN < MAX_BULLETS; i++) bullets[decN++] = young[i];
    for (u16 i = fogR, n = fogN; n-- && decN < MAX_BULLETS;) { bullets[decN++] = fog[i].b; if (++i == NF) i = 0; }
}
static void decDraw(void) {
    if (!decN) return;
    if (!decT || !clearT) { decN = 0; return; }
    u16 c = (16 - decT--) >> 2; const u16 a0 = 0x8000 | TA(2, T_DECAY + c), a1 = 0x8000 | TA(1, T_DECAY + 4 + c), pl = pellet; u16* const m0 = MAPROW0 + 32;
    for (Bullet *b = bullets, *e = bullets + decN; b < e; b++) {
        u16 x = b->x += b->vx, y = b->y += b->vy; x -= FX(4); y -= FX(4); if (x >= FX(224) || y >= FX(224)) continue;
        u16* m = m0 + ((y >> 4) & 0x3E0) + (x >> 9); if (!*m) *m = b->tab == pl ? a0 : a1;
    }
}
// Cercles fins de TH05 (circles_add_growing, circles_add_shrinking) : 17 images, rayon de 4 a 132 pixels PC-98 ; en pointilles dans le plan A, sans sprite. Une tuile, retournee, donne un pas de 4 pixels
#define NCI 4
#define T_CDOT 10                                // tuile systeme inutilisee ; couleur 14 : bleu pale (9) en palette 2, chair (13) en palette 3
static const u32 cDot[8] = {0, 0x0EE00000, 0x0EE00000, 0, 0, 0, 0, 0};
static struct { u8 t, grow; u16 at; s16 x, y; } circ[NCI]; static s8 cPt[17][10][2];
static __attribute__((noinline)) void circAdd(s16 X, s16 Y, bool grow, u8 pal) { for (u16 i = 0; i < NCI; i++) if (!circ[i].t) { circ[i].t = 17; circ[i].grow = grow; circ[i].at = 0x8000 | TA(pal, T_CDOT); circ[i].x = PX(X); circ[i].y = PX(Y); return; } }
extern const u16 cx_tab[224], cy_tab[224];       // voir bullets.s
static inline void cDotAt(u8* m0, u16 x, u16 y, u16 at) { if (x < 224 && y < 224) { u16 v = cx_tab[x] | cy_tab[y], *m = (u16*)(m0 + (s16)(v & 0x7FE)); if (!*m) *m = at | (v & 0x1800); } }
static void circDraw(void) {
    u8* const m0 = (u8*)(MAPROW0 + 32);
    for (u16 i = 0; i < NCI; i++) if (circ[i].t) {
        u16 k = --circ[i].t; if (circ[i].grow) k = 16 - k;
        const s8* p = cPt[k][0]; const s16 X = circ[i].x, Y = circ[i].y; const u16 at = circ[i].at;
        for (u16 n = 2 + (k >> 1); n--; p += 2) {
            s16 a = p[0], b = p[1];
            cDotAt(m0, X + a, Y + b, at); cDotAt(m0, X - b, Y + a, at); cDotAt(m0, X - a, Y - b, at); cDotAt(m0, X + b, Y - a, at);
        }
    }
}
static void fogClear(void) { fogR = fogW = fogN = cgR = cgN = 0; fogG = NULL; }
static u8 cloudCol(u16 kind) { if (kind == pellet) return 0; if (kind & 0x8000) { u16 f = (kind >> 7) & 15; return f == D_GREEN || f == V_RED || f == STAR5 ? 2 : 1; } return ((kind >> 9) & 3) == RED ? 2 : 1; }
static void fogOpen(s16 x, s16 y, u8 sp, u16 kind) {     // sp : 2 ou 3 ; file pleine : tir immediat
    fogG = NULL; decN = 0; if (cgN >= NCG) return;
    u16 w = cgR + cgN; if (w >= NCG) w -= NCG;
    fogG = &cg[w]; *fogG = (Cloud){0, 0, cloudCol(kind), 0, x, y, 0, 0}; fogAdv = sp == 3 ? -3 : 6;
}
static void fogDir(u8 a, u16 speed) {            // tir dans une seule direction : le nuage avance avec lui
    s16 k = mulu(speed, 597) >> 8, vx = mul16(sin_tab[a + 64], k) >> 8, vy = mul16(sin_tab[a], k) >> 8;
    if (fogAdv < 0) { fogG->x -= vx * 8; fogG->y -= vy * 8; } else { fogG->x += vx; fogG->y += vy; }
    fogG->dx = mul16(vx, 85) >> 8; fogG->dy = mul16(vy, 85) >> 8;
}
static void fogClose(void) {
    Cloud* g = fogG; if (!g) return;
    fogG = NULL; if (!g->n) return;
    if (!(g->dx | g->dy)) for (u16 i = cgR, n = cgN; n--;) { Cloud* c = &cg[i]; if (++i == NCG) i = 0; if (!(c->dx | c->dy) && (g->col || !c->col) && (u16)(c->x - g->x + 128) < 256 && (u16)(c->y - g->y + 128) < 256) c->hide = 1; }      // cache par le nouveau, plus grand
    cgN++;
}
static void fogOut(Cloud* c) {                   // fin du nuage : ses boulettes rejoignent les listes
    for (u16 n = c->n; n--;) {
        const Fog* f = &fog[fogR]; if (++fogR == NF) fogR = 0; fogN--;
        if (f->k && ny < (f->k == 1 ? NYD : NY)) { young[ny] = f->b; yg[ny++] = f->q; continue; }
        if (f->k && (f->q.turn & 1)) continue;
        Bullet* b = &bullets[ctx.count++]; *b = f->b; if (f->k && !f->q.turn) { b->vx = f->q.vx; b->vy = f->q.vy; }
    }
    if (++cgR == NCG) cgR = 0; cgN--;
}
static void fogUpdate(void) {
    for (u16 i = cgR, n = cgN; n--;) { Cloud* c = &cg[i]; if (++i == NCG) i = 0; if (c->age++) { c->x += c->dx; c->y += c->dy; } }
    while (cgN && cg[cgR].age >= 18) fogOut(&cg[cgR]);
}
static void fogFlush(void) { while (cgN) fogOut(&cg[cgR]); }
static void fogDraw(void) {
    static const u8 T[4] = {0, 9, 13, 17}; u16 i = cgR + cgN, m = 0; if (i >= NCG) i -= NCG;      // du plus recent au plus ancien : les grands devant
    for (u16 n = cgN; n-- && m < 16;) {
        if (!i) i = NCG; const Cloud* c = &cg[--i]; if (c->hide || c->age < 2) continue;
        u16 f = (c->age - 2) >> 2; s16 x = (c->x >> 6) - 4, y = (c->y >> 6) - 4; m++;
        if (!c->col && f) spr(x - 4, y - 4, SZ(1, 1), TA(2, T_CLOUD + 20 + f));
        else if (c->col && !f) spr(x - 12, y - 12, SZ(3, 3), TA(3 - c->col, T_CLOUD));
        else spr(x - 8, y - 8, SZ(2, 2), TA(c->col == 2 ? 1 : 2, T_CLOUD + (c->col ? T[f] : 17)));
    }
}
static struct { s16 x, y; } v72[256];             // vitesse de depart (72) des boulettes qui ralentissent, par angle : deux multiplications de moins
static void addBullet(s16 x, s16 y, u8 a, u16 speed, u16 kind, bool decel) {        // x, y en 10.6 ; vitesse en 1/16 px PC-98
    if ((u16)x >= FX(232) || (u16)y >= FX(232) || NBUL >= maxB) return;
    kind = dirKind(kind, a); s16 c = sin_tab[a + 64], s = sin_tab[a]; s16 k = mulu(speed, 597) >> 8;      // *7/3
    s16 vx = ((mul16(c, k)) >> 8) & ~1, vy = (mul16(s, k)) >> 8;
    if (fogG && fogN < NF) {
        x += mul16(vx, fogAdv); y += mul16(vy, fogAdv); if ((u16)x >= FX(232) || (u16)y >= FX(232)) return;
        Fog* f = &fog[fogW]; if (++fogW == NF) fogW = 0; fogN++; fogG->n++; f->b.x = x; f->b.y = y; f->b.tab = kind; f->k = decel;
        if (decel) { s16 wx = v72[a].x, wy = v72[a].y; f->b.vx = wx; f->b.vy = wy; f->q = (Young){vx, vy, ((wx - vx) >> 3) & ~1, (wy - vy) >> 3, 32, 0, 0, 0}; } else { f->b.vx = vx; f->b.vy = vy; }
        return;
    }
    if (decel && ny < NYD) {                                           // part a 4,5 px/image puis ralentit pendant 32 images
        Bullet* b = &young[ny]; Young* q = &yg[ny++]; s16 wx = v72[a].x, wy = v72[a].y;        // ecart applique en 8 paliers
        b->x = x; b->y = y; b->vx = wx; b->vy = wy; b->tab = kind;
        q->vx = vx; q->vy = vy; q->dx = ((wx - vx) >> 3) & ~1; q->dy = (wy - vy) >> 3; q->t = 32; q->turn = 0;
        return;
    }
    Bullet* b = &bullets[ctx.count++]; b->x = x; b->y = y; b->vx = vx; b->vy = vy; b->tab = kind;
}
static u16 playperf = 32;                       // difficulte dynamique : vitesse des boulettes x playperf/32, piles plus ou moins longues
static u16 tune(u16 v) { u16 h = (v & 255) >> 1; v = (mulu(h, playperf) >> 5) + h; return v > 128 ? 128 : v < 8 ? 8 : v; }
// Rangs : memes reglages que TH05 (bullet_template_tune_*, select_for_rank). RAW : motif que l'original ne regle pas ; FIXV : vitesse independante de playperf
enum { R_EASY, R_NORMAL, R_HARD, R_LUNATIC }; static u8 rank = R_NORMAL;        // Normal pendant l'Extra
#define RAW 0x80
#define RK(e,n,h,l) (rank == R_NORMAL ? (n) : rank == R_EASY ? (e) : rank == R_HARD ? (h) : (l))
static u16 ringN(u16 n) { return rank == R_NORMAL ? n : rank == R_EASY ? n >> 1 : rank == R_HARD ? n + min(n >> 2, 6) : n + min(n / 3, 12); }
static u16 rndN(u16 n) { return RK(n >> 1, n, n + (n >> 1), n << 1); }
static u8 lastDs;                               // ouverture du dernier eventail tire : TH05 s'en sert en Easy pour raccourcir les files
static void rankTune(Tmpl* t) {
    u8 b = t->group & ~1;
    if (b == BG_STACK) { if (playperf >= 38) t->stack++; else if (playperf <= 24 && t->stack >= 2) t->stack--; }
    if (rank == R_NORMAL || b > BG_RANDOM) return;
    switch (b) {
    case BG_SINGLE: if (rank == R_HARD) { t->group += BG_STACK; t->stack = 2; t->dstack = 6; } else if (rank == R_LUNATIC) { t->group += BG_SPREAD; t->spread = 3; t->dspread = 6; } break;
    case BG_SPREAD: case BG_SPREAD_STACK:
        if (rank == R_LUNATIC) t->spread += 2; else if (rank == R_EASY) { if (t->spread >= 3) t->spread -= 2; } else if (b == BG_SPREAD_STACK) t->dstack += t->dstack >> 1;
        break;
    case BG_STACK: if (rank == R_EASY) { t->dstack -= t->dstack >> 2; if (lastDs >= 2 && t->stack > 1) t->stack--; } else { t->dstack += t->dstack >> 1; if (rank == R_LUNATIC) t->stack++; } break;
    case BG_RANDOM: t->spread = rndN(t->spread); break;
    default: t->spread = ringN(t->spread);
    }
}
static void shotCleared(const Tmpl* t0) {         // boulettes tirees pendant un effacement : 100 points chacune, comme TH05 (rien si l'effacement finit avant 17 images)
    Tmpl t = *t0; if (!(t.spawn & RAW)) rankTune(&t); u8 b = t.group & ~1; u16 n = 1;
    if (b == BG_SPREAD || b == BG_RING || b == BG_SPREAD_STACK || b == BG_RING_STACK || t.group == BG_RANDOM || t.group == BG_RANDOM_SPEED) n = t.spread ? t.spread : 1;
    if (b == BG_STACK || b == BG_SPREAD_STACK || b == BG_RING_STACK) n *= t.stack;
    score += mulu(n, 100);
}
static void shoot(const Tmpl* t0, s16 ex, s16 ey, bool special) {
    if (t0->dspread) lastDs = t0->dspread;
    if (clearT) { if (clearT > 16) shotCleared(t0); return; }
    Tmpl tt; const Tmpl* t = t0;
    if (playperf != 32 || rank != R_NORMAL || (t0->speed & 1) || (u8)(t0->speed - 8) > 120) { tt = *t0; if (!(tt.spawn & RAW)) rankTune(&tt); if (!(tt.spawn & FIXV)) tt.speed = tune(tt.speed); t = &tt; }
    s16 x = T106(ex + t->ox) + FX(4), y = T106(ey + t->oy) + FX(4);
    if ((u16)x >= FX(232) || (u16)y >= FX(232)) return;
    u16 kind = kindOf(t->pat);
    bool dec = !special && !(t->spawn & BST_NO_DECEL) && t->speed < 64;     // decide pour tout le groupe, comme l'original
    u8 g = t->group, a = t->angle; u16 n = 1, st = 1, base = g & ~1;
    { u8 sp = t->spawn & 15; if (sp == 2 || sp == 3) fogOpen(x, y, sp, kind); }
    if (g == BG_RANDOM || g == BG_RANDOM_SPEED) {
        for (n = t->spread ? t->spread : 1; n--;) addBullet(x, y, a + rnd(), t->speed + (g == BG_RANDOM_SPEED ? (rnd() & 31) : 0), kind, dec);
        fogClose(); return;
    }
    if ((g & 1)) a += aim(x - FX(4), y - FX(4));
    if (base == BG_SPREAD || base == BG_RING || base == BG_SPREAD_STACK || base == BG_RING_STACK) n = t->spread ? t->spread : 1;
    if (base == BG_STACK || base == BG_SPREAD_STACK || base == BG_RING_STACK) st = t->stack;
    if (fogG && base != BG_RING && base != BG_RING_STACK && (n == 1 || mulu(n, t->dspread) <= 64)) fogDir(a, t->speed);
    if (g == BG_STACK && !dec && !fogG) {                                                    // meme direction : vitesses par simple addition, en 10.10
        s16 c = sin_tab[a + 64], s = sin_tab[a], k = (t->speed * 597) >> 4, d = (t->dstack * 597) >> 4;
        s16 hx = (mul16(c, k)) >> 8, hy = (mul16(s, k)) >> 8, ix = (mul16(c, d)) >> 8, iy = (mul16(s, d)) >> 8;
        Bullet* b = &bullets[ctx.count]; kind = dirKind(kind, a);
        for (; st-- && ctx.count < maxB; b++, ctx.count++, hx += ix, hy += iy) { b->x = x; b->y = y; b->vx = (hx >> 4) & ~1; b->vy = hy >> 4; b->tab = kind; }
        return;
    }
    u16 v = t->speed; bool isRing = base == BG_RING || base == BG_RING_STACK;
    for (; st--; v += t->dstack) {
        if (isRing) { u16 q = 0, step = 65536UL / n; for (u16 i = 0; i < n; i++, q += step) addBullet(x, y, a + (q >> 8), v, kind, dec); }
        else { u8 q = a - (((n - 1) * t->dspread) >> 1); u16 h = (n & 1) || !(t->dspread & 1) ? 0xFFFF : (n >> 1) - 1; for (u16 i = 0; i < n; i++, q += t->dspread) { addBullet(x, y, q, v, kind, dec); if (i == h) q--; } }      // nombre pair, pas impair : les deux du milieu sont resserrees d'un cran, comme TH05
    }
    fogClose();
}
static void addTurnK(s16 x, s16 y, u8 a, u8 speed, s8 turn, u16 kind, u8 mode) {    // mouvements speciaux de TH05, un seul virage ou rebond
    if (!speed) return;
    if (mode & FIXV) mode &= ~FIXV; else speed = tune(speed);
    bool fg = fogG && fogN < NF; if ((!fg && ny >= NY) || NBUL >= maxB) { if (!(mode & 1)) addBullet(x, y, a, speed, kind, FALSE); return; }
    Fog* fo = &fog[fogW]; Bullet* b = fg ? &fo->b : &young[ny]; s16 c = sin_tab[a + 64], s = sin_tab[a], k = (speed * 597) >> 4;       // vitesse en 10.10, -1/16 px PC-98 par image
    Young* y1 = fg ? &fo->q : &yg[ny++]; *y1 = (Young){(mul16(c, k)) >> 8, (mul16(s, k)) >> 8, (mul16(c, 75)) >> 8, (mul16(s, 75)) >> 8, speed, mode, a + turn, speed};
    if (mode == 3) { y1->dx = -y1->dx; y1->dy = -y1->dy; } if (!(mode & 1) || mode == 3) y1->t = 254;
    if (mode == 11) { y1->dx = 0; y1->dy = -37; y1->t = 254; } else if (mode == 13) { y1->dx = -2 * y1->dx; y1->dy = -2 * y1->dy; y1->t = 254; }      // 11 : pesanteur ; 13 : accelere deux fois plus
    b->x = x; b->y = y; b->vx = (y1->vx >> 4) & ~1; b->vy = y1->vy >> 4; b->tab = dirKind(kind, a);
    if (fg) { b->x += mul16(b->vx, fogAdv); b->y += mul16(b->vy, fogAdv); if (b->x >= FX(232) || b->y >= FX(232)) return; fo->k = 2; if (++fogW == NF) fogW = 0; fogN++; fogG->n++; }
}
static void addTurn(s16 x, s16 y, u8 a, u8 speed, s8 turn, u16 kind) { addTurnK(x, y, a, speed, turn, kind, 1); }
u32 young_fast(Bullet* b, Young* q, u32 n);
static void youngUpdate(void) {                 // une boulette sur deux a chaque image, avec deux pas de temps
    s16 i = ny - 1; if ((i ^ frame) & 1) i--;
    for (; i >= 0; i -= 2) {
        u32 r = young_fast(&young[i], &yg[i], (i >> 1) + 1); if (!r) break;       // le cas courant, en assembleur ; s'arrete sur une boulette a traiter ici
        i = (((u16)r - 1) << 1) | (i & 1); Bullet* b = &young[i]; Young* q = &yg[i]; if (r >> 16) goto out;
        u8 t = q->t = q->t > 2 ? q->t - 2 : 0;
        if (!t) {                                                                                 // vitesse finale : passe dans la liste principale
            if (q->turn == 7 || q->turn == 9) {                                                                   // premier des deux virages : repart et ralentit de nouveau
                u8 a = q->a, v = q->speed; s16 c = sin_tab[a + 64], s = sin_tab[a], k = (v * 597) >> 4; q->vx = mul16(c, k) >> 8; q->vy = mul16(s, k) >> 8; q->dx = mul16(c, 75) >> 8; q->dy = mul16(s, 75) >> 8;
                b->vx = ((q->vx >> 4) & ~1) | (b->vx & 1); b->vy = q->vy >> 4; b->tab = dirKind(b->tab, a); q->a = a + (q->turn == 7 ? 0x40 : -0x40); q->turn = 1; q->t = v; continue;
            }
            if (q->turn == 5) q->a = aim(b->x - FX(4), b->y - FX(4));
            if ((q->turn & 1) && q->turn < 11) { s16 k = ((u16)q->speed * 597) >> 8; u8 a = q->a; b->tab = dirKind(b->tab, a); b->vx = (((mul16(sin_tab[a + 64], k)) >> 8) & ~1) | (b->vx & 1); b->vy = (mul16(sin_tab[a], k)) >> 8; }
            else if (!q->turn) { b->vx = q->vx | (b->vx & 1); b->vy = q->vy; }
            if (ctx.count < MAX_BULLETS) bullets[ctx.count++] = *b;
        } else {
            if (q->turn == 2) {
                s16 nx = b->x + 2 * b->vx, my = b->y + 2 * b->vy; bool h = nx < FX(4) || nx >= FX(228);
                if (h || my < FX(4)) { if (h) b->vx = -(b->vx & ~1) | (b->vx & 1); else b->vy = -b->vy; if ((b->tab & 0x8400) == 0x8000) b->tab = (b->tab & 0xFF80) | (((h ? 64 : 0) - (b->tab & 0x7C)) & 0x7C); if (ctx.count < MAX_BULLETS) bullets[ctx.count++] = *b; }
                else if (my < FX(232)) continue;
                goto out;
            }
            if (q->turn) { { s16 v = q->vx -= q->dx, w = q->vy -= q->dy; b->vx = ((v >> 4) & ~1) | (b->vx & 1); b->vy = w >> 4; } }
            else if (!(t & 2)) { b->vx -= q->dx; b->vy -= q->dy; }
            if ((u16)(b->x + 2 * b->vx) < FX(232) && (u16)(b->y + 2 * b->vy) < FX(232)) continue;
        }
    out:
        ny--; *b = young[ny]; *q = yg[ny];
    }
}
#define ND 24
typedef struct { u8 on, a, slot, edge, neg, steep, n, ext, age, move, thin; u16 k, tile, v, d0, d1; s16 x, y; } Dart;      // on : 1 actif, 2 a 12 s'efface ; thin : son troncon est devenu un trait ; d0, d1 : debut et fin, en 1/64 px
static void dartAdd(s16 x, s16 y, u8 a, u16 speed, u16 move, u8 edge); static Dart tr[ND]; static u16 dKey[16]; static void dartEnd(Dart* d) { d->on = 2; d->v >>= 1; dKey[d->slot] = 0; }
static void dartsEnd(void) { for (Dart* d = tr; d < tr + ND; d++) if (d->on == 1) dartEnd(d); }
static const StageData* st0;                    // niveau en cours
static void boom(s16 x, s16 y) { for (u16 i = 0; i < NB; i++) if (!booms[i].on) { booms[i] = (Boom){x, y, 0, 1}; if (i >= bmHi) bmHi = i + 1; break; } }
volatile u16 stageN;                            // niveau en cours, lu aussi par les tests
static void vel(s16* vx, s16* vy, u8 a, u16 speed) { *vx = (mul16(sin_tab[a + 64], (s16)speed)) >> 8; *vy = (mul16(sin_tab[a], (s16)speed)) >> 8; }
#include "items.h"
// ------------------------------------------------------------------ ennemis : machine virtuelle des scripts .STD
#define S8(v) ((s16)(s8)(v))
static inline void evel(Enemy* e) { vel(&e->vx, &e->vy, e->angle, e->speed); }
static bool emove(Enemy* e) {                   // vrai si sorti de l'ecran
    e->x += e->vx; e->y += e->vy;
    if ((e->clip & 1) && (u16)(e->x + SP(16)) >= (u16)SP(416)) return TRUE;
    if ((e->clip & 2) && (u16)(e->y + SP(16)) >= (u16)SP(400)) return TRUE;
    return FALSE;
}
u16 scrollDelta;                         // defilement du decor pendant cette image, unites PC-98
u16 zako;                                // ennemis visibles
static u16 room = 110;                          // Extra : boulettes admises, moins quand beaucoup d'ennemis sont en vie
static void fireE(const Tmpl* t0, s16 x, s16 y) {            // Extra : a mi-charge, salves allegees ; ecran plein, plus de tir
    if (stageN == EXTRA) {
        static u8 skip; u16 c = NBUL; if (c > room || (room < 95 && c > 30 && (++skip & 1))) return;      // plus de 14 ennemis en vie : une salve sur deux
        if (c > room >> 1) { Tmpl t = *t0; if (t.stack > 1) t.stack = (t.stack + 1) >> 1; if (t.spread > 5) t.spread = (t.spread + 1) >> 1; shoot(&t, x, y, FALSE); return; }
    }
    shoot(t0, x, y, FALSE);
}
// Tir a concentration de TH05 (spawn 1 ou 0x11) : un anneau de 8 points se referme en 32 images la ou etait l'ennemi, puis les boulettes partent de son centre, meme s'il est mort. Huit anneaux au plus, les tirs en trop sont perdus
#define NG 8
#define T_GDOTS  (T_BOOM + 56)                  // memes points, emplacements 13, 9, 8, 3 et 2
#define T_GDOT 9                                // tuile systeme inutilisee : point plein de la couleur 9 d'origine, blanc bleute
static const u32 gDot[8] = {0, 0x00EEE000, 0x0EEEEE00, 0x0EEEEE00, 0x0EEEEE00, 0x00EEE000, 0, 0};
static struct { u8 on, only; u16 at; s16 x, y, mx, my; Tmpl t; } gath[NG];      // only : anneau de charge d'un boss, sans tir au bout
static u16 gatherR; static u8 gatherQ;           // charge en cours : TH05 lance trois anneaux, a deux images d'ecart (gather_add_only_3stack)
static void gatherBoss(void);
static s8 gPt[33][4];                           // deux points par image d'age, les six autres par quarts de tour
static void gatherInit(void) { for (u16 k = 0; k < 17; k++) { u16 n = 2 + (k >> 1); for (u16 i = 0; i < n; i++) { s16 dx, dy; vel(&dx, &dy, (i * 64 + 32) / n, (4 + 8 * k) * 7 / 12); cPt[k][i][0] = dx; cPt[k][i][1] = dy; } }
    for (u16 f = 0; f < 33; f++) for (u16 k = 0; k < 2; k++) { s16 dx, dy; vel(&dx, &dy, f * 2 + k * 32, ((32 - f) * 7) / 6); gPt[f][k * 2] = dx; gPt[f][k * 2 + 1] = dy; } }
static void eShoot(const Enemy* e) {
    if ((e->t.spawn & 15) != 1) { fireE(&e->t, e->x, e->y); return; }
    if (e->t.dspread) lastDs = e->t.dspread;
    for (u16 i = 0; i < NG; i++) if (!gath[i].on) {
        gath[i].on = 1; gath[i].only = 0; gath[i].at = TA(2, T_GDOT); gath[i].x = e->x + e->t.ox; gath[i].y = e->y + e->t.oy; gath[i].mx = PX(gath[i].x); gath[i].my = PX(gath[i].y);
        Tmpl* t = &gath[i].t; *t = e->t; t->ox = t->oy = 0; rankTune(t); t->spawn = (t->spawn & ~15) | RAW; return;      // reglage du rang au depart, vitesse et visee a l'arrivee
    }
}
static void gatherUpdate(void) {                // apres les ennemis et le boss : l'image de creation compte
    gatherBoss();
    for (u16 i = 0; i < NG; i++) if (gath[i].on) { u8 f = ++gath[i].on; if (f == 33) { if (gath[i].only) continue; fireE(&gath[i].t, gath[i].x, gath[i].y); } else if (f > 33) gath[i].on = 0; }
}
static void gatherDraw(void) {                  // au-dela de deux anneaux, un point sur deux a chaque image
    u16 n = 0; for (u16 i = 0; i < NG; i++) if (gath[i].on && gath[i].on < 33) n++;
    if (!n) return;
    for (u16 i = 0; i < NG; i++) if (gath[i].on && gath[i].on < 33) {
        const s8* p = gPt[gath[i].on - 1]; s16 x = gath[i].mx - 3, y = gath[i].my - 3;
        for (u16 k = 0; k < 2; k++, p += 2) {
            if (n > 2 && ((frame ^ i ^ k) & 1)) continue;
            s16 a = p[0], b = p[1]; const s16 c[4][2] = {{a, b}, {-b, a}, {-a, -b}, {b, -a}};
            for (u16 q = 0; q < 4; q++) { s16 X = x + c[q][0], Y = y + c[q][1]; if (X > -8 && X < PF && Y > -8 && Y < PF) spr(X, Y, SZ(1, 1), gath[i].at); }
        }
    }
}
struct { u16 st, gone; s16 px, py, ry; u16 bomb; } ec; u32 en_run(Enemy* e, Enemy* end);
_Static_assert(sizeof(Enemy) == 62 && __builtin_offsetof(Enemy, run) == 23 && __builtin_offsetof(Enemy, x) == 30 && __builtin_offsetof(Enemy, hp) == 38 && __builtin_offsetof(Enemy, dur) == 60, "voir enemies.s");
static void runScript(Enemy* e) {
    const u8* const base = e->base;
    for (u16 guard = 0; guard < 64; guard++) {
        const u8* p = base + e->ip; u8 a = p[1]; u16 len, dur; bool first = e->frame == 0;
        switch (p[0]) {
        // --- instructions qui durent plusieurs images
        case 2:  if (first) { e->angle = a; e->speed = p[2]; evel(e); } if (emove(e)) goto gone; dur = p[3]; len = 4; break;
        case 3:  if (first) evel(e); if (emove(e)) goto gone; dur = a; len = 2; break;
        case 4:  if (first) { e->speed = a; evel(e); } if (emove(e)) goto gone; dur = p[2]; len = 3; break;
        case 5: case 6:
            if (first) { e->angle = a; e->speed = p[2]; e->dangle = p[3]; }
            evel(e); if (p[0] == 6) { e->vx += S8(p[4]); e->vy += S8(p[5]); dur = p[6]; len = 7; } else { dur = p[4]; len = 5; }
            if (emove(e)) goto gone;
            e->angle += e->dangle; break;
        case 7: case 8:
            evel(e); if (p[0] == 8) { e->vx += S8(a); e->vy += S8(p[2]); dur = p[3]; len = 4; } else { dur = a; len = 2; }
            if (emove(e)) goto gone;
            e->angle += e->dangle; break;
        case 9:  dur = a; len = 2; break;
        case 10: if (first) e->vx = 0; e->vy = scrollDelta; if (emove(e)) goto gone; dur = a; len = 2; break;
        case 11: case 12: {
            if (first) { e->angle = 0; e->dangle = p[2]; }
            s16 w = (mul16(sin_tab[e->angle + 64], a)) >> 8, l = S8(p[3]);
            if (p[0] == 11) { e->vx = w; e->vy = l; } else { e->vx = l; e->vy = w; }
            if (emove(e)) goto gone;
            e->angle += e->dangle; dur = p[4]; len = 5; break; }
        case 44: e->x = (s16)(a | p[2] << 8); e->y = (s16)(p[3] | p[4] << 8); dur = 0; len = 5; break;
        case 45: e->x += (s16)(a | p[2] << 8); e->y += (s16)(p[3] | p[4] << 8); dur = 0; len = 5; break;
        case 54: if (emove(e)) goto gone; dur = a; len = 2; break;
        // --- instructions immediates
        case 1:  e->pat = a; e->hp = p[2] | p[3] << 8; e->score = p[4] | p[5] << 8; e->damageable = 1; e->kills = 1; e->ip += 6; continue;
        case 13: e->speed = p[2]; e->angle = a + aim(T106(e->x), T106(e->y)); evel(e); e->ip += 3; continue;
        case 14: e->angle += a; evel(e); e->ip += 2; continue;
        case 15: e->speed += a; evel(e); e->ip += 2; continue;
        case 16: e->angle = rnd(); e->ip += 1; continue;
        case 17: case 55:
            if (stageN == 5 && ctx.count > 40 && e->t.spread == 16) { e->t.spread = 8; shoot(&e->t, e->x, e->y, FALSE); e->t.spread = 16; }      // ecran deja charge : anneau allege
            else eShoot(e);
            e->ip += 1; continue;
        case 57: { Tmpl q = e->t; q.spawn |= FIXV; shoot(&q, e->x, e->y, FALSE); } e->ip += 1; continue;
        case 18: e->autofire = 0; e->t.spawn = a; e->t.group = p[2]; e->t.angle = p[3]; e->t.speed = p[4]; e->t.pat = p[5]; e->ip += 6; continue;
        case 19: e->t.spawn = a; e->ip += 2; continue;
        case 20: e->t.ox = (s16)(a | p[2] << 8); e->t.oy = (s16)(p[3] | p[4] << 8); e->ip += 5; continue;
        case 21: e->t.angle = a; e->ip += 2; continue;
        case 22: case 31: e->t.angle += a; e->ip += 2; continue;
        case 23: e->t.angle = rnd(); e->ip += 1; continue;
        case 24: e->t.pat = a; e->ip += 2; continue;
        case 25: e->t.speed = a; e->ip += 2; continue;
        case 26: e->t.speed += a; e->ip += 2; continue;
        case 27: e->t.group = a; e->ip += 2; continue;
        case 28: { s16 v = playperf > 32 ? a - (mulu(a, playperf - 32) >> 6) : a + (mulu(a, 32 - playperf) >> 6); e->afint = rank == R_EASY || v > 255 ? 255 : v < 16 ? 16 : v; } e->ip += 2; continue;
        case 29: e->autofire = 1; e->ip += 1; continue;
        case 30: e->autofire = 0; e->ip += 1; continue;
        case 32: e->t.spread = a; e->t.dspread = p[2]; e->ip += 3; continue;
        case 33: e->t.stack = a; e->t.dstack = p[2]; e->ip += 3; continue;
        case 34: e->clip |= 1; e->ip += 1; continue;
        case 35: e->clip |= 2; e->ip += 1; continue;
        case 36: e->clip = 3; e->ip += 1; continue;
        case 37: e->cels = a; e->cframes = p[2]; e->cel = e->celF = 0; e->ip += 3; continue;
        case 38: se(a); e->ip += 2; continue;
        case 39: e->pat = a; e->ip += 2; continue;
        case 40: e->damageable = 0; e->autofire = 0; e->ip += 1; continue;
        case 41: e->damageable = 1; e->autofire = rank == R_LUNATIC; e->ip += 1; continue;          // tir auto seulement en Lunatic
        case 42: e->kills = 0; e->ip += 1; continue;
        case 43: e->kills = 1; e->ip += 1; continue;
        case 46: e->pat += a; e->ip += 2; continue;
        case 47: e->angle = a; e->speed = p[2]; evel(e); e->ip += 3; continue;
        case 48: e->angle = e->left ? a : 128 - a; e->speed = p[2]; evel(e); e->ip += 3; continue;
        case 49: e->speed = a; evel(e); e->ip += 2; continue;
        case 50: case 51: if (e->loop >= p[2]) { e->loop = 0; e->ip += 3; } else { e->loop++; e->ip -= a; } continue;
        case 52: e->ip += a == e->sub ? 3 : 3 + p[2]; continue;
        case 53: e->ip -= a; continue;
        case 56: e->special = a; e->ip += 2; continue;
        case 58: e->t.angle = a + aim(T106(e->x + e->t.ox), T106(e->y + e->t.oy)); e->ip += 2; continue;
        default: goto gone;                                                         // 0 = fin du script
        }
        if (dur > e->frame) { e->frame++; u8 o = p[0]; e->run = (o >= 2 && o <= 4) || o == 54 ? 1 : o == 10 ? 2 : o == 9 ? 3 : 0; e->dur = dur; e->len = len; } else { e->frame = 0; e->ip += len; }
        return;
    }
    return;
gone:
    e->on = 0;
}
static const Wave* wave;
static void spawnEnemy(const Wave* w) {
    for (Enemy* e = en; e < en + NE; e++) if (!e->on) {
        if (e - en >= enHi) enHi = e - en + 1;
        memset(e, 0, sizeof(Enemy)); e->on = 1; e->script = w->script; e->base = &st0->code[st0->script[w->script]];
        e->x = w->x == 15984 ? (s16)(random() % SP(384)) : w->x; e->y = w->y == 15984 ? (s16)(random() % SP(368)) : w->y;
        e->left = e->x < SP(192); e->item = w->item; e->sub = w->sub; e->cels = 1; e->cframes = 4; e->pat = 0;
        e->autofire = rank == R_LUNATIC; e->afcur = rnd(); e->afint = 128; e->t.group = BG_FORCESINGLE | BG_AIMED; e->t.speed = 42; return;
    }
}
// Impacts de TH05 : un tir qui touche laisse une image de 12 trames, propre au personnage et au type de tir, au sixieme de sa vitesse ; une etincelle un tir sur deux. Etincelles aussi au frolement et a la mort d'un ennemi
#define NHIT 16
#define NSPK 20
typedef struct { u8 age, k; s16 x, y, vx, vy; } Fx; static Fx hits[NHIT], spk[NSPK]; static u8 hitI, spkI, hitAlt;
static void spark(s16 x, s16 y, u8 a, u8 v) {    // 10.6, centre ; v : 0 lente (2 a 4 px), 1 moyenne (4 a 6), 2 rapide (8 a 10)
    if (dbg[0] > 88) return;                     // image precedente deja pleine : pas d'etincelle
    Fx* p = &spk[spkI]; if (++spkI == NSPK) spkI = 0; if (p->age) return;
    s16 vx = v72[a].x, vy = v72[a].y; if (v == 2) { vx <<= 1; vy <<= 1; } else if (!v) { vx = (vx >> 1) + (vx >> 3); vy = (vy >> 1) + (vy >> 3); }
    p->age = 1; p->x = x; p->y = y; p->vx = vx; p->vy = vy;
}
static void killEnemy(Enemy* e) {
    s16 x = PX(e->x), y = PX(e->y); boom(x, y); for (u16 i = 0; i < 7; i++) spark(FX(x), FX(y), rnd(), 1); se(SE_KILL); score += (u32)e->score * 10; kills++; res.killed++; res.gone++; e->on = 0;
    if (e->item == 255) dropNext(e->x, e->y);      /* 254 = rien, 255 = suivant */ else if (e->item <= I_FULLPOWER) drop(e->x, e->y, e->item);
}
static u16 nShots, shotHalf; Shot* row[8];                            // tirs actifs de l'image, ranges par bandes de 32 pixels
static __attribute__((noinline)) void sparkRing(s16 X, s16 Y, u8 v) {      // couronne d'etincelles des mini-boss : 20 au lieu de 48, remplace celles en cours
    s16 x = FX(PX(X)), y = FX(PX(Y)); for (u16 i = 0; i < NSPK; i++) { u16 a = i * 13, k = v; Fx* p = &spk[i]; s16 vx = v72[a & 255].x, vy = v72[a & 255].y; if (k == 2) { vx <<= 1; vy <<= 1; } else if (k == 3) { vx *= 3; vy *= 3; } p->age = 1; p->x = x; p->y = y; p->vx = vx; p->vy = vy; }
}
static void hitFx(const Shot* s) {
    s16 x = (s16)s->x - FX(4), y = (s16)s->y - FX(4); if (++hitAlt & 1) spark(x, y, rnd(), 2);
    Fx* p = &hits[hitI]; if (++hitI == NHIT) hitI = 0; if (p->age) return;
    p->age = 1; p->k = T_HIT + (((s->attr & 0x7FF) - T_SHOT) & 8 ? 4 : 0) - 512; p->x = x; p->y = y; p->vx = (s->vx >> 3) + (s->vx >> 5); p->vy = (s->vy >> 3) + (s->vy >> 5);
}
static inline void spr8(s16 x, s16 y, u16 at) { VDPSprite* o = sp++; o->y = (y >> 6) + 124; ((u16*)o)[1] = ++spi; o->attribut = at; o->x = (x >> 6) + 124; }      // deja dans le terrain
static void hitsDraw(void) {                     // devant le boss et les ennemis
    static const u8 C[13] = {0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3};
    for (Fx* p = hits; p < hits + NHIT; p++) if (p->age) {
        if (spi < 72) spr8(p->x, p->y, TA(1, 512) + p->k + C[p->age]);
        p->x += p->vx; p->y += p->vy; if (++p->age > 12) p->age = 0;
    }
}
static void fxDraw(void) {                       // en dernier : ne prend que les sprites restants
    static const u8 SC[8] = {0, 1, 2, 3, 1, 2, 3, 4};
    for (Fx* p = spk + (frame & 1); p < spk + NSPK; p += 2) if (p->age) {      // etincelles : une sur deux par image, avec un pas double
        s16 x = p->x += p->vx << 1, y = p->y += p->vy << 1; u8 g = p->age += 2;
        if ((u16)(x + FX(4)) >= FX(232) || (u16)(y + FX(4)) >= FX(232) || g > 40) { p->age = 0; continue; }
        p->vy += 5; if (spi < 80) spr8(x, y, TA(1, T_SPARK) + SC[(g >> 1) & 7]);
    }
}
static u16 hitShots(s16 x, s16 y, s16 rx, s16 ry) {     // degats recus, en pixels MD ; le n-ieme tir qui touche dans la meme image compte pour 1/n
    u16 d = 0, n = 0; if (shotHalf) ry += chr == MIMA ? 6 : 4;       // un pas double ne doit pas sauter par-dessus la cible
    s16 k = (y - ry + 4) >> 5, e = (y + ry + 4) >> 5; if (k < 0) k = 0; if (e > 7) e = 7;
    u16 x0 = FX(x - rx + 4), y0 = FX(y - ry + 4), w = FX(rx) * 2, h = FX(ry) * 2;
    for (; k <= e; k++) for (Shot* s = row[k]; s; s = s->next) {
        if ((u16)(s->x - x0) > w || (u16)(s->y - y0) > h) continue;      // x d'abord : les bandes ont deja trie en y
        u16 v = ++n == 1 ? s->dmg : divu(s->dmg, n); d += v ? v : 1; hitFx(s); s->y = 0x8000;
    }
    return d;
}
static u16 bossShots(u16 d) {                    // corrections de TH05 selon le personnage, contre un boss
    if (chr == MARISA || chr == MIMA) return divu((u32)d << 2, 5);
    return stageN == EXTRA ? ((u32)d * 5) >> 2 : chr == REIMU ? divu((u32)d << 3, 7) : d;
}
static u16 bombHits(s16 x, s16 y, s16 rx, s16 ry) {             // degats de la bombe, toutes les 4 images ; Marisa : 22 de plus dans l'axe du rayon
    if (!bombT || (bombT & 3)) return 0;
    u16 d = charas[chr].bombDmg, el = charas[chr].bombT - bombT; s16 dx = x - px;
    return chr == MARISA && el >= 16 && el < 80 && dx >= -rx && dx <= rx && y - ry <= py ? d + 22 : d;
}
static bool touch;                              // contact avec un ennemi ou un laser
// Meme test pour un ennemi courant (demi-boite 9 x 7), sans aucun calcul quand rien ne le touche
static u16 hitZako(s16 x, s16 y, s16 ry) {
    s16 k = (y - ry + 4) >> 5, e = (y + ry + 4) >> 5; if (k < 0) k = 0; if (e > 7) e = 7;
    Shot *s = row[k], *s2 = e != k ? row[e] : NULL; if (!s) { s = s2; s2 = NULL; if (!s) return 0; }
    u16 x0 = FX(x - 9 + 4), y0 = FX(y - ry + 4), h = ry << 7, d = 0, n = 0;
    while (TRUE) {
        do { if ((u16)(s->x - x0) <= FX(18) && (u16)(s->y - y0) <= h) { u16 v = ++n == 1 ? s->dmg : divu(s->dmg, n); d += v ? v : 1; hitFx(s); s->y = 0x8000; } } while ((s = s->next));
        if (!s2) break;
        s = s2; s2 = NULL;
    }
    return d;
}
static __attribute__((noinline)) void enemiesRun(void) {
    const u16 n7 = stageN; const s16 ry = 7 + (shotHalf ? chr == MIMA ? 6 : 4 : 0); const bool weak = (chr == REIMU && n7 == EXTRA) || chr == YUUKA, bomb = bombT && !(bombT & 3);
    const s16 X = mul16(px, 7022) >> 8, Y = mul16(py, 7022) >> 8;     // pas de tir a moins de 48 px du joueur
    ec.gone = 0; ec.px = px; ec.py = py; ec.ry = ry; ec.bomb = bomb;
    for (Enemy *e = en, *const eE = en + enHi; (e = (Enemy*)en_run(e, eE)); e++) {      // le cas courant est traite dans enemies.s ; ici, ce qui reste a partir de l'etape st
        const u16 st = ec.st;
        if (!st) { runScript(e); if (!e->on) { res.gone++; continue; } e->age++; e->mx = PX(e->x); e->my = PX(e->y); }
        s16 x = e->mx, y = e->my;
        if (st < 2 && e->kills) { s16 dx = x - px, dy = y - py; if (dx > -7 && dx < 7 && dy > -7 && dy < 7) { touch = TRUE; killEnemy(e); continue; } }
        if (st < 3 && e->damageable && e->hp != -1 && x > -9 && x < 233 && y > -9 && y < 215) {
            zako++;
            u16 d = hitZako(x, y, ry); if (bomb) d += bombHits(x, y, 9, 7);
            if (d) {
                if (weak) d = divu((u32)d << 2, 5); PTS(d);
                if (d && e->hp == -2) se(SE_CLANK);
                if (d && e->hp != -2) { if (d >= (u16)e->hp) { killEnemy(e); continue; } e->hp -= d; e->on = 0x81; }
            }
        }
        if ((st == 3 || (e->autofire && ++e->afcur >= e->afint)) && e->y < SP(304) && ((u16)(e->x - X + SP(48)) >= SP(96) || (u16)(e->y - Y + SP(48)) >= SP(96))) { e->afcur = 0; if (n7 != 5 || ctx.count < 90) eShoot(e); }
    }
    res.gone += ec.gone;
}
static void enemies(void) {
    room = zako > 28 ? 60 : 130 - (zako * 5 >> 1); zako = 0; while (enHi && !en[enHi - 1].on) enHi--;
    if (enHi) enemiesRun();
}
// ------------------------------------------------------------------ boss (mini-boss et Sara), unites PC-98
enum { B_NONE, B_MID, B_SARA, B_LOUISE, B_MID2, B_ALICE, B_MID3, B_DUO, B_YUKI, B_MAI, B_MID4, B_YUMEKO, B_MID5, B_SHINKI, B_MID6, B_EXALICE };
#define MIDBIG(k) ((k) == B_MID2 || (k) == B_MID3 || (k) == B_MID4 || (k) == B_MID5 || (k) == B_MID6)
#define BIGBOSS(k) ((k) == B_SARA || (k) == B_LOUISE || (k) == B_ALICE || ((k) >= B_DUO && (k) <= B_MAI) || (k) == B_YUMEKO || (k) == B_SHINKI || (k) == B_EXALICE)
typedef struct { s16 x, y, hp, hpMax, hpEnd, f; u8 kind, mode, angle, pat, seen, prev, ydir, hurt, dying, speed, side; s16 vx, vy, cx, r; s8 drift; } Boss;
Boss bo, b2; u16 bossPhase;                     // b2 : Yuki pendant le duo
static struct { u8 delay, stacks, cw, ccw, speed, frames, spread, balls, interval; } st;
static struct { u8 on, n, a[8], w, end; s16 ox[8]; } las; static u8 lasFz; static s16 lfx, lfy;       // end : s'amincit puis disparait ; lasers issus du boss : n directions, largeur w (dangereux a 8) ; lasFz : origine figee en lfx, lfy
static Tmpl tp;
#define FIRE() shoot(&tp, bo.x, bo.y, FALSE)
#define FIRES() shoot(&tp, bo.x, bo.y, TRUE)
static void ringAdd(const Boss* b, bool first) {
    static const u16 C[5][2] = {{TA(2, T_GDOT), TA(2, T_GDOTS)}, {TA(1, T_GDOT), TA(1, T_GDOTS)}, {TA(1, T_GDOTS), TA(1, T_GDOT)}, {TA(2, T_GDOTS + 1), TA(2, T_GDOTS + 2)}, {TA(2, T_GDOTS + 3), TA(2, T_GDOTS + 4)}};      // couleurs 9 et 8 ; 7 et 6 ; 6 et 7 ; 11 et 10 ; 3 et 2
    u16 c = b->kind == B_YUMEKO || b->kind == B_SHINKI ? 1 : b->kind == B_EXALICE ? 2 : b->kind == B_MID3 ? 3 : b->kind == B_MID5 ? 4 : 0;
    for (u16 i = 0; i < NG; i++) if (!gath[i].on) { gath[i].on = gath[i].only = 1; gath[i].at = C[c][!first]; gath[i].mx = PX(b->x); gath[i].my = PX(b->y); return; }
}
static void gatherBoss(void) {
    if (!gatherR) { if (gatherQ == 255) gatherQ = 0; } else if (!gatherQ) gatherQ = 1;
    if (!gatherQ || gatherQ == 255) return;
    if (gatherQ & 1) { ringAdd(&bo, gatherQ == 1); if (bo.kind == B_DUO) ringAdd(&b2, gatherQ == 1); }
    if (++gatherQ > 5) gatherQ = 255;
}
static void saraRings(void) {                   // arrivee de Sara : cinq grands anneaux de 32 points se referment sur elle en 32 images, un toutes les 8 images
    s16 t = bo.f + (bossPhase ? 32 : -224), x = PX(bo.x) - 3, y = PX(bo.y) - 3; if (t < 0) return;
    for (u16 k = 0; k < 5; k++, t -= 8) if (t >= 0 && t < 32) { u8 a = t * 3; s16 r = (320 - 10 * t) * 7 / 12; for (u16 i = 0; i < 32; i++, a += 8) { s16 dx, dy; vel(&dx, &dy, a, r); spr(x + dx, y + dy, SZ(1, 1), TA(2, k ? T_GDOTS : T_GDOT)); } }
}
enum { STAY = 0, RIGHTP = 4, LEFTP = 6, SPIN = 8 };     // images de Sara
static s16 hitRx;                               // demi-largeur de la cible quand elle n'est pas standard (ailes de Shinki)
static void hurtBoss(Boss* b, bool hittable) {
    s16 x = PX(b->x), y = PX(b->y), r = b->kind == B_MID && bossPhase < 2 ? 7 : 14; u16 d = hitShots(x, y, hitRx ? hitRx : r, r);
    if (b == &bo && BIGBOSS(bo.kind)) { s16 dx = x - px, dy = y - py; if (dx >= -9 && dx <= 9 && dy >= -9 && dy <= 9) touch = TRUE; }      // boss_hittest_player : le toucher tue
    if (bombT) d >>= 2; d = bossShots(d + bombHits(x, y, hitRx ? hitRx : 14, 14)); PTS(d);              // tirs divises par 4 pendant une bombe
    b->hurt = d && hittable; if (d) se(hittable ? SE_HIT : SE_CLANK); if (hittable) b->hp -= d;
}
static void bossDamage(bool hittable) { hurtBoss(&bo, hittable); }
#include "explosion.h"
static void midStart(void) { memset(&bo, 0, sizeof bo); bo.kind = B_MID; bo.x = SP(192); bo.y = SP(96); bo.hp = bo.hpMax = 1000; bo.pat = 20; bossPhase = 0; }
static bool won;                                // la phase s'est terminee par les tirs, pas au temps
static void phaseWon(bool to, u16 units) {       // cinq objets et des points a chaque changement de phase
    won = !to; if (to) return;
    bonusUnits(units, 1000, bo.x, bo.y);
    for (u16 i = 0; i < 5; i++) drop(bo.x - SP(64) + (random() & 2047), bo.y - SP(64) + (random() & 2047), power >= POWER_MAX ? I_POINT : i == 2 ? I_BIGPOWER : I_POWER);
    if (bo.kind == B_EXALICE) zap(TRUE); else clearBullets();
}
static __attribute__((noinline)) void midEnd(u8 item) {
    md.t = 1; md.r = 0; md.x = PX(bo.x) - 12; md.y = PX(bo.y) - 12; shk(10, 1); sparkRing(bo.x, bo.y, 2);
    static const u8 U[N_STAGES] = {5, 15, 15, 15, 30, 0, 30};
    if (bo.hp <= 0) { zap(FALSE); bonusUnits(U[stageN], 1280, bo.x, bo.y); drop(bo.x, bo.y, item); }
    bo.kind = B_NONE; se(SE_BIG);
}
static void midUpdate(void) {
    u16 f = ++bo.f; tp.ox = tp.oy = 0;
    if (bossPhase == 0) { if (!(f & 7) && f <= 32) rondDark((f >> 3) - 1); if (f >= 256) { bossPhase = 1; bo.f = 0; bo.pat = 24; } return; }
    if (bossPhase == 1) { bossDamage(FALSE); if (f >= 128) { bossPhase = 2; bo.f = 0; bo.mode = 0xE0; } return; }
    if (f % (bo.hp <= 200 ? 12 : 16) == 0) {
        tp.spawn = 0; tp.pat = 0; tp.speed = SP(2); tp.group = BG_SPREAD; tp.spread = 4; tp.dspread = 2; tp.angle = bo.mode; bo.mode += 0x14; FIRES();
        tp.group = BG_SINGLE; tp.speed = 24; tp.pat = 44; tp.spawn = 2; tp.angle = rnd(); vel(&tp.ox, &tp.oy, tp.angle, SP(32)); FIRE();
    }
    bossDamage(TRUE);
    u16 rr = bo.hp > 0 ? 1000 - bo.hp : 1000; s16 dx, dy; vel(&dx, &dy, bo.angle, rr + (rr * 3 >> 7));         // cercle qui s'elargit avec les degats
    bo.x = SP(192) + dx; bo.y = SP(96) + dy; bo.angle -= 2;
    if (bo.hp <= 0 || f >= 1500) midEnd(I_BIGPOWER);
}
// Mini-boss du niveau 2 : la roue ailee, qui tourne en spirale puis perd ses ailes
static void mid2Start(void) { memset(&bo, 0, sizeof bo); bo.kind = B_MID2; bo.x = SP(192); bo.y = SP(-32); bo.hp = bo.hpMax = 1400; bossPhase = 0; }
static void mid2Update(void) {
    u16 f = ++bo.f; tp.ox = tp.oy = 0; tp.angle = rnd(); tp.speed = 24;
    switch (bossPhase) {
    case 0: bo.y += 8; bossDamage(FALSE); if (f >= 256) { bossPhase = 1; bo.f = 0; bo.angle = 0; bo.r = 0; bo.drift = 0x20; bo.cx = SP(192); bo.vy = bo.y; } return;
    case 1: {
        if ((stageT & 15) == 0) {
            tp.spawn = 0x10; tp.pat = 48; tp.group = BG_STACK; tp.stack = 3; tp.dstack = 8; FIRE();
            tp.spawn = 0x12; tp.pat = 0; tp.group = BG_RANDOM_SPEED; tp.spread = bo.hp <= 600 ? 6 : bo.hp <= 800 ? 4 : 3; FIRE();
        }
        s16 dx, dy; vel(&dx, &dy, bo.angle, bo.r); bo.x = bo.cx + dx; bo.y = bo.vy + dy;     // le centre derive, le rayon enfle et se resserre
        bo.cx += bo.drift; if (bo.cx < SP(128)) bo.drift += 2; else if (bo.cx > SP(256)) bo.drift -= 2;
        if (!bo.side) { bo.r += 16; if (bo.r > SP(64)) bo.side = 1; } else { bo.r -= 16; if (bo.r <= 16) bo.side = 0; }
        bo.angle -= 2; bossDamage(TRUE);
        if (f >= 1000 || bo.hp <= 400) { if (f < 1000) { bonusUnits(5, 1280, bo.x, bo.y); clearBullets(); } bossPhase = 2; bo.f = 0; bo.pat = 4; bo.vx = bo.x > SP(192) ? -1 : 0; bo.vy = bo.y > SP(64) ? -1 : 0; se(SE_BLAST); sparkRing(bo.x, bo.y, 1); }
        return; }
    default:
        bo.x += bo.vx; bo.y += bo.vy;           // derive tres lente
        if ((stageT & 3) == 0) { tp.spawn = 0x10; tp.pat = 44; tp.group = BG_STACK; tp.stack = 3; tp.dstack = 15; FIRE(); }
        bossDamage(TRUE); if (bo.hp <= 0 || f >= 800) midEnd(I_BOMB);
    }
}
static bool flyB(Boss* b, s16 f, s16 speed, s16 n) {     // deplacement aleatoire de n images, comme flystep_random_for
    if (f < 0) return FALSE;
    if (f == 0) {
        if (b->x < SP(144)) b->angle = -0x30 + (rnd() % 0x60); else if (b->x > SP(240)) b->angle = 0x30 + (rnd() & 0x60); else b->angle = rnd();
        if ((b->ydir == 1 && b->angle < 0x80) || (b->ydir == 2 && b->angle >= 0x80)) b->angle = -b->angle;
        b->ydir = 0;
    }
    s16 vx, vy; vel(&vx, &vy, b->angle, speed - f * 2); b->x += vx; b->y += vy; b->pat = vx < 0 ? LEFTP : RIGHTP;
    s16 low = b->kind == B_EXALICE ? SP(96) : SP(128), top = b->kind == B_EXALICE ? SP(48) : SP(24); if (b->y < top) { b->y = top; b->ydir = 2; } else if (b->y > low) { b->y = low; b->ydir = 1; }
    if (b->kind == B_EXALICE) b->x = clamp(b->x, SP(64), SP(320)); else b->x = clamp(b->x, SP(32), SP(352));
    if (f >= n) { b->pat = STAY; return TRUE; }
    return FALSE;
}
static bool flystep(s16 f) { return flyB(&bo, f, SP(4), 28); }
static void saraStart(void) { memset(&bo, 0, sizeof bo); bo.kind = B_SARA; bo.x = SP(192); bo.y = SP(64); bo.hp = bo.hpMax = 4650; bo.hpEnd = 2550; bossPhase = 0; las.on = 0; }
static bool sel(u16 delay, u16 max) {           // entre deux motifs ; vrai = temps ecoule
    if (!flystep(bo.f - delay)) return FALSE;
    bo.f = 0; if (++bo.seen >= max) return TRUE;
    do bo.mode = 1 + (random() & 3); while (bo.mode == bo.prev);
    bo.prev = bo.mode; return FALSE;
}
static void nextPhase(s16 hpEnd, u8 type) { bo.hp = bo.hpEnd; bo.hpEnd = hpEnd; bo.f = 0; bo.mode = 0; bo.seen = 0; bo.prev = 0; bo.pat = STAY; bossPhase++; gatherR = 0; lasFz = 0; explSmall(bo.x, bo.y, type); }
static void ballBlue(u8* a, s8 d) {
    if (bo.f & 1) return;
    tp.spawn = 2; tp.pat = 44; tp.group = BG_SINGLE; tp.angle = *a; tp.speed = 24; FIRE(); *a += d;
}
static void sara2(void) {
    u16 f = bo.f;
    if (f < 16) { gatherR = (16 - f) * 3; if (f == 1) { st.ccw = 0x80; st.cw = 0; st.stacks = 8; se(SE_CHARGE); } return; }
    gatherR = 0; if (flystep(f - 16)) { bo.f = 0; bo.mode = 0; f = 0; }
    switch (bo.mode ? bo.mode : bo.prev) {
    case 1: ballBlue(&st.ccw, -10); break;
    case 2: ballBlue(&st.cw, 10); break;
    case 3: if (f == 32) { tp.spawn = 0x12; tp.pat = 48; tp.group = BG_SPREAD_STACK | BG_AIMED; tp.angle = 0; tp.spread = 5; tp.dspread = 0x10; tp.stack = 5; tp.dstack = 7; tp.speed = 16; FIRE(); se(SE_BLAST); } break;
    case 4: if (f % 8 == 0) { tp.spawn = 0x12; tp.pat = 48; tp.group = BG_STACK; tp.angle = bo.angle + st.stacks - 0x80; tp.stack = 8; tp.dstack = 6; tp.speed = 16; FIRE(); se(SE_BLAST); st.stacks -= 8; } break;
    }
}
static void sara3(void) {
    u16 f = bo.f;
    if (f < 32) { if (f >= 16) gatherR = (32 - f) * 3; if (f == 16) { bo.pat = SPIN; st.cw = 0x38; st.ccw = 0x48; st.speed = 24; se(SE_CHARGE); } return; }
    gatherR = 0; u16 m = f < 64 ? 1 : f < 96 ? 2 : f < 128 ? 4 : 8;                     // elle tourne de moins en moins vite
    if (f < 160 && f % m == 0) if (++bo.pat >= SPIN + 4) bo.pat = SPIN;
    switch (bo.mode) {
    case 1: if (f % 8 == 0) {
            tp.spawn = 0x10; tp.pat = 0; tp.group = BG_SPREAD; tp.angle = random() % (f * 2) - f + 0x40; tp.spread = 3; tp.dspread = 3; tp.speed = 16 + (random() & 31); FIRES();
            tp.spawn = 3; tp.pat = 44; tp.group = BG_SINGLE; tp.angle = random() % (f * 2) - f + 0x40; tp.speed = 24 + (random() & 31); FIRE(); se(SE_KILL);
        } break;
    case 2: if (f % 16 == 0) { tp.spawn = 2; tp.pat = 48; tp.group = BG_RING; tp.angle = rnd(); tp.speed = 32; tp.spread = 12; FIRE(); se(SE_KILL); } break;
    default: if (f % 8 == 0) {
            u8* a = bo.mode == 3 ? &st.cw : &st.ccw;
            tp.spawn = 0; tp.pat = 44; tp.group = BG_RING; tp.spread = 3; tp.angle = *a; tp.speed = f % 16 == 0 ? st.speed >> 1 : st.speed; FIRE(); se(SE_KILL);
            *a += bo.mode == 3 ? 6 : -6; st.speed += 4;
        }
    }
    if (f >= st.frames) { bo.f = 0; bo.mode = 0; bo.pat = STAY; }
}
static void sara4(void) {
    u16 f = bo.f;
    if (f == 1) bo.pat = SPIN;
    if (f % 8 == 0) if (++bo.pat >= SPIN + 4) bo.pat = SPIN;
    if (f == 32) { las.on = 1; las.end = lasFz = 0; las.n = 2; las.w = 0; las.a[0] = 0xE0; las.a[1] = 0xA0; st.spread = 0; st.balls = 1; st.interval = 1; se(SE_LASER); }
    if (f <= 32) return;
    if (f == 64) se(SE_LASER_ON);
    if (f >= 64 && las.w < 8) las.w++;
    if (f % st.interval == 0 && las.a[1] > 0x4A) {
        las.a[0]++; u8 a = --las.a[1]; if (a == 0x80 || a == 0x60 || a == 0x58 || a == 0x50) st.interval++;
    }
    if (f % 16 == 0) {
        tp.spawn = 0x10 | RAW; tp.pat = 0; tp.angle = st.spread; tp.group = BG_SPREAD; tp.spread = 5 + rank; tp.dspread = 1; tp.speed = 32; FIRES();
        tp.group = BG_RANDOM_SPEED; tp.speed = 16; tp.spread = st.balls; tp.pat = 44; FIRE(); st.spread += 0x0E;
    }
    if (f % 64 == 0 && st.balls < 8) st.balls++;
}
static void bgStage(void); static u8 beaten;                               // faux si le dernier motif s'est termine au temps : pas de bonus
static void lasStop(void) {                     // plein : il s'amincit sur place en huit images ; encore en visee : il disparait
    if (!las.on || las.end) return; if (las.w < 8) { las.on = 0; return; }
    las.end = 1; if (!lasFz) { lasFz = 1; lfx = bo.x; lfy = bo.y; }
}
static void bossEnd(void) { lasStop(); gatherR = 0; if (!bo.dying) { beaten = bo.hp <= 0; bossPhase++; bo.dying = 1; bo.f = 0; bo.hurt = 0; } }
static void bossDying(u8 pat) {                 // 32 images de petites explosions, puis la grande : boulettes converties et bonus
    static const u8 U[N_STAGES] = {10, 10, 10, 70, 65, 65, 200}; u16 f = bo.f; bo.pat = pat;
    if (f == 1) { explSmall(bo.x, bo.y, ET_CIRCLE); se(SE_BOMB); } else if (f == 16) explSmall(bo.x, bo.y, ET_VERT);
    if (f > 32) blast = 1 + ((f - 32) >> 3);
    if (f == 32) { explBig(bo.x, bo.y); inv = 255; bgStage(); if (beaten) { zap(FALSE); bonusUnits(bo.kind == B_YUKI ? 50 : U[stageN], 1000, bo.x, bo.y); } }
    else if (f == 96) { slowMo = blast = 0; bo.kind = B_NONE; over = 2; }
}
static void saraUpdate(void) {
    u16 f = ++bo.f; tp.ox = tp.oy = 0;
    switch (bossPhase) {
    case 0: bossDamage(FALSE); if (f >= 256) { bossPhase = 1; bo.f = 0; gatherR = 0; se(SE_BOMB); } break;
    case 1: bossDamage(FALSE); if (f >= 32) { bossPhase = 2; bo.f = 0; bo.mode = 0; bo.seen = 0; bo.prev = 0; st.delay = 64; } break;
    case 2: {
        bool to = FALSE;
        if (!bo.mode) to = sel(st.delay, 32); else { sara2(); if (!bo.f && st.delay > 12) st.delay -= 12; }
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) { u8 p = bo.prev; phaseWon(to, 5); nextPhase(450, ET_NW_SE); bo.prev = p; st.frames = 80; }
        break; }
    case 3: {
        bool to = FALSE;
        if (!bo.mode) to = sel(16, 24); else { sara3(); if (!bo.f && st.frames < 180) st.frames += 24; }
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) { phaseWon(to, 5); nextPhase(0, ET_SW_NE); }
        break; }
    case 4: sara4(); bossDamage(TRUE); if (bo.hp <= 0 || f >= 1300) bossEnd(); break;
    default: bossDying(SPIN);
    }
}
// ------------------------------------------------------------------ Louise (niveau 2)
enum { L_STAY = 0, L_GATHER = 4, L_OPEN = 8 };
static void louiseStart(void) { memset(&bo, 0, sizeof bo); bo.kind = B_LOUISE; bo.x = SP(192); bo.y = SP(64); bo.hp = bo.hpMax = 4400; bo.hpEnd = 3000; bossPhase = 0; las.on = 0; }
static bool drift(u16 speed, u16 dur) {         // glisse au hasard en rebondissant sur les bords de sa zone ; vrai = temps ecoule
    if (bo.f == 1) vel(&bo.vx, &bo.vy, rnd(), speed);
    bo.x += bo.vx; bo.y += bo.vy;
    if (bo.x <= SP(48) || bo.x >= SP(336)) bo.vx = -bo.vx;
    if (bo.y <= SP(48) || bo.y >= SP(96)) bo.vy = -bo.vy;
    return bo.f >= (s16)dur;
}
static u8 charge(u16 dur) {                     // 0 = se concentre, 1 = premiere image du tir, 2 = tir, 3 = fini
    u16 f = bo.f; if (f < 16) return 0;
    if (f < 32) { bo.pat = L_GATHER; gatherR = (32 - f) * 3; if (f == 16) se(SE_CHARGE); return 0; }
    gatherR = 0; if (f == 32) { bo.pat = L_OPEN; return 1; }
    if (f < dur) return 2;
    bo.mode = 0; bo.f = 0; bo.pat = L_STAY; return 3;
}
static void louiseSpiral(void) {                // deux eventails opposes qui tournent et accelerent
    u8 c = charge(0x40); if (!c || c == 3) return;
    if (c == 1) {
        tp.spawn = 0; tp.pat = 44; tp.group = BG_SPREAD; tp.speed = bo.speed; tp.spread = 5; tp.dspread = 6;
        bo.side ^= 1; tp.angle = bo.side ? 0x20 : 0x60; se(SE_BLAST); if (bo.speed < 0x24) bo.speed += 4;
    }
    if (bo.f & 1) return;
    FIRE(); tp.angle += 0x80; FIRE(); tp.angle += bo.side ? 0x87 : 0x79; tp.speed += 4;
}
static void sweepRay(void) {                    // une file : chaque boulette part 40 plus vite que sa vitesse finale et ralentit en 32 images ; 220 boulettes au plus, comme TH05
    if (clearT) { FIRE(); return; }
    s16 x = T106(bo.x) + FX(4), y = T106(bo.y) + FX(4), c = sin_tab[tp.angle + 64], s = sin_tab[tp.angle]; u16 v = tune(tp.speed), kind = dirKind(kindOf(tp.pat), tp.angle), mx = min(maxB, 220);
    fogOpen(x, y, 2, kindOf(tp.pat)); if (fogG) fogDir(tp.angle, v);
    s16 w = mulu(72 - v, 597) >> 8, wx = (mul16(c, w) >> 8) & ~1, wy = mul16(s, w) >> 8;
    for (u16 i = tp.stack; i-- && (fogG ? fogN < NF : ny < NY) && NBUL < mx; v += tp.dstack) {
        s16 k = mulu(v, 597) >> 8, vx = (mul16(c, k) >> 8) & ~1, vy = mul16(s, k) >> 8; Fog* fo = &fog[fogW]; Bullet* b = fogG ? &fo->b : &young[ny]; Young* q = fogG ? &fo->q : &yg[ny++];
        if (fogG) { fo->k = 2; if (++fogW == NF) fogW = 0; fogN++; fogG->n++; }
        b->x = fogG ? x + vx * 6 : x; b->y = fogG ? y + vy * 6 : y; b->vx = vx + wx; b->vy = vy + wy; b->tab = kind; q->vx = vx; q->vy = vy; q->dx = (wx >> 3) & ~1; q->dy = wy >> 3; q->t = 32; q->turn = 0;
    }
    fogClose();
}
static void louiseSweep(void) {                 // rayons qui balaient un tour complet
    u8 c = charge(0x60); if (!c || c == 3) return;
    if (c == 1) { tp.spawn = RAW; tp.pat = 84; tp.group = BG_STACK; tp.speed = 32; tp.stack = RK(10, 12, 12, 14); tp.dstack = RK(5, 5, 6, 6); tp.angle = -0x40; return; }
    if (bo.f & 1) return;
    sweepRay(); tp.angle += bo.side ? -8 : 8; se(SE_BLAST);
}
static void louiseCross(void) {                 // 32 boulettes d'un coup : appel direct, sans repasser par shoot()
    u16 f = bo.f; if ((f & 31) || clearT) return;
    s16 x = T106(bo.x) + FX(4), y = T106(bo.y) + FX(4); u16 v = SP(3); u8 a = f & 63 ? 0x64 : 0x24, m = f & 63 ? -0x40 : 0x40; fogOpen(x, y, 3, KIND(SMALL, PALE));
    for (u16 i = 0; i < 8; i++, a += 8, v -= 5) {           // Hard : chaque boulette doublee ; Lunatic : triplee
        for (u16 k = 0; k < RK(1, 1, 2, 3); k++) {
            u8 d = rank == R_LUNATIC ? k * 6 - 6 : 0, A = a + d, b = m - a + d; u16 w = tune(v); bool dc = w < 64; if (rank == R_HARD) w += k * 6;
            addBullet(x, y, A, w, KIND(SMALL, PALE), dc); addBullet(x, y, A + 0x80, w, KIND(SMALL, PALE), dc); addBullet(x, y, b, w, KIND(SMALL, PALE), dc); addBullet(x, y, b + 0x80, w, KIND(SMALL, PALE), dc);
        }
    }
    fogClose();
}
static void louiseLasers(void) {                // 15 lasers projetes l'un apres l'autre, en eventail
    static u8 a, k; u8 c = charge(0x80); if (!c || c == 3) return;
    if (c == 1) { a = -16; k = 0; bo.side = random() & 1; }
    if ((bo.f & 3) || k >= 15) return;
    u8 b = bo.side ? a : 128 - a;
    if (!clearT) dartAdd(bo.x, bo.y, b, tune(104), 30, 13); k++; a += 10; se(SE_LASER);
}
static void louiseRings(void) {                 // 5 anneaux de 24 qui s'arretent puis repartent de biais ; un anneau par image
    static u8 a0, v; static s8 turn; u8 c = charge(0x40); s16 x = T106(bo.x) + FX(4), y = T106(bo.y) + FX(4);
    if (c == 1) { a0 = aim(x - FX(4), y - FX(4)); v = tune(bo.speed); turn = random() & 1 ? 0x20 : -0x20; if (bo.speed < 0x20) bo.speed += 4; se(SE_BLAST); }
    if (!c || c == 3 || bo.f >= 37 || clearT) return;
    fogOpen(x, y, 2, DIRK(V_RED)); u16 n = ringN(24), w = divu(65535, n); for (u16 i = 0, q = 0; i < n; i++, q += w) addTurnK(x, y, a0 + (q >> 8), v, turn, DIRK(V_RED), 1 | FIXV); fogClose();
    v += 9;
}
static void louiseUpdate(void) {
    u16 f = ++bo.f; bool to = FALSE; tp.ox = tp.oy = 0;
    switch (bossPhase) {
    case 0: bossDamage(FALSE); if (f >= 128) { bossPhase = 1; bo.f = 0; gatherR = 0; se(SE_BOMB); } break;
    case 1: bossDamage(FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; bo.mode = 1; bo.seen = 0; bo.speed = 0x18; bo.side = 0; } break;
    case 2:
        if (!bo.mode) { if (drift(16, 96)) { bo.f = 0; bo.mode = 1 + (++bo.seen & 1); to = bo.seen >= 20; } }
        else if (bo.mode == 1) louiseSpiral(); else louiseSweep();
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) { phaseWon(to, 10); nextPhase(1900, ET_NW_SE); }
        break;
    case 3: case 6: bossDamage(TRUE); if (f >= 64) { bo.f = 0; bossPhase++; bo.pat = L_OPEN; } break;
    case 4:
        louiseCross(); if (drift(14, 128)) { bo.f = 0; to = ++bo.seen >= 20; }
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) { phaseWon(to, 10); nextPhase(500, ET_SW_NE); bo.prev = 0; bo.speed = 0x14; }
        break;
    case 5:
        if (!bo.mode) { if (drift(48, 48)) { bo.f = 0; bo.mode = 1 + bo.prev; bo.prev ^= 1; to = ++bo.seen >= 20; } }
        else if (bo.mode == 1) louiseLasers(); else louiseRings();
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) { phaseWon(to, 10); nextPhase(0, ET_NW_SE); }
        break;
    case 7:
        if ((f & 31) == 0) { tp.spawn = 0x12; tp.group = BG_SPREAD | BG_AIMED; tp.pat = 0; tp.speed = 32; tp.spread = 32; tp.dspread = 2; tp.angle = f & 63 ? -0x1F : 0x1F; FIRES(); se(SE_KILL); }
        if (drift(8, 128)) { bo.f = 0; to = ++bo.seen >= 10; }
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) bossEnd();
        break;
    default: bossDying(L_STAY);
    }
}
// ------------------------------------------------------------------ niveau 3 : mini-boss qui se teleporte, puis Alice et ses deux poupees
static void fireT(s16 x, s16 y, u8 spawn, u8 group, u8 angle, u8 speed, u8 pat, u8 spread, u8 dspread, u8 stack, u8 dstack) {
    tp = (Tmpl){spawn, group, angle, speed, pat, spread, dspread, stack, dstack, 0, 0}; shoot(&tp, x, y, FALSE);
}
static void mid3Start(void) { memset(&bo, 0, sizeof bo); bo.kind = B_MID3; bo.x = SP(192); bo.y = SP(-32); bo.hp = bo.hpMax = 1400; bossPhase = 0; }
static void mid3Update(void) {
    u16 f = ++bo.f;
    if (!bossPhase) { bo.y += 8; bossDamage(FALSE); if (f >= 192) { bossPhase = 1; bo.f = 0; bo.mode = 1; bo.seen = 1; } return; }
    if (!bo.mode) {
        if (f >= 32) { bo.mode = bo.seen % 3 + 1; bo.f = 0; if (++bo.seen >= 13) { midEnd(I_1UP); return; } }
    } else if (f < 32) { gatherR = (32 - f) * 2; if (f == 1) { se(SE_CHARGE); bo.pat = 2; } else if (f == 16) bo.pat = 3; }
    else if (f <= 64) {
        gatherR = 0; if (!(f & 15)) {
            u16 k = (f >> 4) - 2; s16 x = bo.x, y = bo.y;
            if (bo.mode == 1) { static const u8 q[3][4] = {{24, 44, 3, 16}, {48, 48, 4, 5}, {32, 44, 7, 10}}; fireT(x, y, 2, BG_SPREAD_STACK, 0x40, q[k][0], q[k][1], q[k][2], q[k][3], 4, 8); }
            else if (bo.mode == 2) { static const u8 q[4][3][2] = {{{1, 0}, {1, 1}, {1, 1}}, {{1, 0}, {2, 4}, {3, 5}}, {{1, 0}, {3, 3}, {4, 5}}, {{1, 0}, {4, 4}, {5, 4}}}; fireT(x, y, 0x12 | RAW, BG_SPREAD_STACK | BG_AIMED, 0, 24, k == 1 ? 48 : 44, q[rank][k][0], q[rank][k][1], 8, 8); }
            else fireT(x, y, 0x12, BG_SPREAD, 0x40, 48, 52, k == 1 ? 21 : 16, k == 1 ? 4 : 8, 0, 0);
            se(SE_BLAST); bo.y -= SP(4);
        }
    } else if (f >= 96 && !(f & 3)) {               // il se referme, disparait et reapparait au-dessus du joueur
        if (!bo.side) { if (++bo.pat >= 12) { bo.pat = 11; bo.y += SP(12); bo.x = clamp((s16)mul16(px, 27), SP(64), SP(320)); bo.side = 1; } }     // 27 = 192/7 : pixels MD -> unites PC-98
        else if (--bo.pat < 4) { bo.pat = 0; bo.side = 0; bo.f = 0; bo.mode = 0; }
    }
    bo.hurt = 0; if (bo.pat < 4) bossDamage(TRUE);
    if (bo.hp <= 0) { gatherR = 0; midEnd(I_1UP); }
}
enum { A_STAY = 0, A_THROW = 2, A_GATHER = 4, A_RIGHT = 6, A_LEFT = 8 };
enum { P_RANDOM, P_STACK, P_FAN, P_RING, P_BASE = 4, P_WAIT, P_NONE };           // comportements des poupees ; les 4 premiers sont tires au sort
typedef struct { u8 on, angle, fn, pat, hurt, dead; u16 f; s16 x, y, tx, ty, hp; } Pup;
static Pup pup[2]; static u16 shield, beamF, beamLen, grp; static s16 pupR;      // shield : 1 cercle, 2 cercle qui se ferme, 3 bouclier tendu entre les poupees
static bool toward(s16* v, s16 t, u8 far, u8 near) {    // rapprochement amorti (diviseurs 2^far puis 2^near) ; vrai = arrive
    s16 d = t - *v, n = d < 0 ? -(-d >> far) : d >> far; if (!n) n = d < 0 ? -(-d >> near) : d >> near;
    if (n) { *v += n; return FALSE; }
    *v = t; return TRUE;
}
static bool aliceTo(void) { bool l = bo.x > SP(192), a = toward(&bo.x, SP(192), 4, 2), b = toward(&bo.y, SP(64), 4, 1); bo.pat = l ? A_LEFT : A_RIGHT; if (a && b) { bo.pat = A_STAY; return TRUE; } return FALSE; }
static bool pupPattern(Pup* p) {                // vrai = motif termine
    u16 f = p->f;
    if (p->fn == P_WAIT) return f >= 96;
    if (p->fn != P_NONE && f == 16) circAdd(p->x, p->y, FALSE, 3);
    if (p->fn == P_NONE || f < 32) return FALSE;
    if (p->fn != P_RANDOM || (f < 64 && (stageT & 1))) p->pat = 4;
    switch (p->fn) {
    case P_RANDOM: if (f < 64 && (stageT & 1)) fireT(p->x, p->y, 0x10, BG_SINGLE, rnd(), 32, 0, 1, 0, 0, 0); break;
    case P_STACK: if (f == 32) fireT(p->x, p->y, 0x10, BG_SPREAD_STACK | BG_AIMED, 0, 24, 0, 3, 18, 5, 5); break;
    case P_FAN: if (f < 64 && !(f & 7)) fireT(p->x, p->y, 0x10, BG_SPREAD | BG_AIMED, 0, 32, 0, 5, 16, 0, 0); break;
    case P_RING: if (f < 64 && !(f & 7)) fireT(p->x, p->y, 0x10, BG_RING | BG_AIMED, 0, 32, 0, 12, 0, 0, 0); break;
    default: if (!(stageT & 31)) fireT(p->x, p->y, 0x10, BG_SPREAD | BG_AIMED, 0, 24, 0, 7, 12, 0, 0); return FALSE;
    }
    if (f >= 96) { p->pat = 0; return TRUE; }
    return FALSE;
}
static void pupUpdate(void) {
    for (Pup* p = pup; p < pup + 2; p++) {
        if (!p->on) continue;
        if (p->dead) {                              // detruite : revient par le haut, et sa perte blesse Alice
            if (++p->dead > 32) { p->dead = 0; p->x = p->tx = SP(192); p->y = SP(-256); p->ty = SP(-16); p->hp = 500; p->pat = 2; p->fn = P_WAIT; bo.hp -= 300; }
            continue;
        }
        if (p->x != p->tx || p->y != p->ty) { toward(&p->x, p->tx, 5, 2); toward(&p->y, p->ty, 5, 2); p->pat = 2; }
        else { p->pat = 0; if (pupPattern(p)) { p->tx = SP(32) + random() % SP(320); p->ty = SP(16) + random() % SP(160); p->fn = random() & 3; p->f = 0; } else p->f++; }
        s16 x = PX(p->x), y = PX(p->y), dx = x - px, dy = y - py; if (dx > -7 && dx < 7 && dy > -7 && dy < 7) touch = TRUE;
        p->hurt = 0; if (shield == 3) continue;
        u16 d = hitShots(x, y, 12, 12) + bombHits(x, y, 12, 12); if (chr == YUUKA) d = divu((u32)d << 2, 5); PTS(d);
        if (d) { p->hurt = 1; se(SE_HIT); p->hp -= d; if (p->hp < 0) { p->dead = 1; boom(x, y); se(SE_KILL); score += 1000; } }
    }
}
static void pupPlace(s16 x0, s16 x1, s16 y, u8 fn, bool heal) {
    pup[0].tx = SP(x0); pup[1].tx = SP(x1); for (u16 i = 0; i < 2; i++) { pup[i].ty = SP(y); pup[i].fn = fn; if (heal) pup[i].hp = 500; }
}
static void pupSpiral(void) {                   // entree des poupees en spirale
    for (u16 i = 0; i < 2; i++) { Pup* p = &pup[i]; s16 dx, dy; vel(&dx, &dy, p->angle, pupR); p->x = p->tx = SP(i ? 288 : 96) + dx; p->y = p->ty = SP(96) + dy; p->angle += i ? 2 : -2; }
    pupR -= SP(2);
}
static void aliceBurst(void) {                  // 64 boulettes au hasard autour d'elle
    u16 f = bo.f; if (f < 64) return;
    if (f > 65) return;                         // en deux images
    if (f == 64) { bo.pat = A_THROW; se(SE_BLAST); } if (clearT) return;
    for (u16 i = 0; i < 16; i++) {
        s16 x = T106(bo.x + (random() % SP(48)) - SP(24)) + FX(4), y = T106(bo.y + (random() % SP(48)) - SP(32)) + FX(4); u16 v = 12 + (random() & 63), k = i & 1 ? KIND(ROUND, BLUE) : pellet;
        fogOpen(x, y, 2, k); for (u16 n = rndN(2); n--;) addBullet(x, y, rnd(), tune(v) + (rnd() & 31), k, tune(v) < 64);
        fogClose();
    }
}
static void aliceGather(void) { u16 f = bo.f; gatherR = f >= 40 && f < 64 ? (64 - f) * 2 : 0; if (f < 64) { bo.pat = A_GATHER; if (f == 40) se(SE_CHARGE); } }
static void alicePattern(void) {
    static u8 a, v; u16 f = bo.f; s16 y = bo.y - SP(8); aliceGather(); if (f < 64) return;
    if (f == 64) { bo.pat = A_STAY; a = bo.side == 4 ? 8 : 0; }
    switch (bo.side) {
    case 0: aliceBurst(); break;
    case 1:                                     // 4 anneaux de 28 : un par image, sinon le tir seul prend un tiers d'image
        if (f == 64) { a = aim(T106(bo.x), T106(y)); v = 24; se(SE_BLAST); }
        if (f < 68 && !clearT) { s16 bx = T106(bo.x) + FX(4), by = T106(y) + FX(4); fogOpen(bx, by, 2, KIND(ROUND, RED)); u16 n = ringN(28), w = divu(65535, n); for (u16 i = 0, q = 0; i < n; i++, q += w) addBullet(bx, by, a + (q >> 8), tune(v), KIND(ROUND, RED), FALSE); v += 8; fogClose(); }
        break;
    case 2: if (f == 64) { fireT(bo.x, y, 0x12, BG_SPREAD_STACK | BG_AIMED, 0, 24, 44, 7, 8, 5, 7); se(SE_BLAST); } break;
    case 3: if (f == 64) {
            if (!clearT) for (u16 i = 0; i < 3; i++) dartAdd(bo.x, y, aim(T106(bo.x), T106(y)) + 16 - (i << 4), tune(80), 40, 7);
            fireT(bo.x, y, 0x12, BG_RANDOM_SPEED, 0, 24, 44, 20, 0, 0, 0); se(SE_LASER);
        } break;
    case 4: if (!(f & 3)) { fireT(bo.x, y, 0x12, BG_STACK | BG_AIMED, a, 24, 44, 0, 0, 8, 7); fireT(bo.x, y, 0x12, BG_STACK | BG_AIMED, -a, 24, 44, 0, 0, 8, 7); a += 5; se(SE_BLAST); } break;
    default: if (!(f & 3)) { fireT(bo.x, y, 0x12, BG_RING, a, 40, 48, 20, 0, 0, 0); a += 2; se(SE_KILL); }
    }
    if (f >= 96) { bo.f = 0; bo.mode = 0; bo.pat = A_STAY; }
}
static bool mirror(s16 x, s16 y) {                // chaque tir qui touche le miroir devient une petite boulette, renvoyee dans une direction au hasard (sub_12842)
    u16 n = 0, ry = shotHalf ? 9 : 5, x0 = FX(x - 33 + 4), y0 = FX(y - ry + 4), h = FX(ry) * 2; Shot* s = shots;
    for (u16 i = nShots; i--; s++) {
        if ((u16)(s->y - y0) > h || (u16)(s->x - x0) > FX(66)) continue;
        u16 v = divu(s->dmg, ++n); PTS(v ? v : 1);
        if (!clearT && (rank != R_EASY || !(stageT & 3))) { u8 a = rnd(); u16 w = tune(24); fogOpen(s->x, FX(y + 4), 2, pellet); if (fogG) fogDir(a, w); addBullet(s->x, FX(y + 4), a, w, pellet, FALSE); if (rank == R_HARD) addBullet(s->x, FX(y + 4), a, w + 6, pellet, FALSE); else if (rank == R_LUNATIC) { addBullet(s->x, FX(y + 4), a - 6, w, pellet, FALSE); addBullet(s->x, FX(y + 4), a + 6, w, pellet, FALSE); } fogClose(); }
        hitFx(s); s->y = 0x8000;
    }
    return n != 0;
}
static void aliceShield(void) {                 // miroir entre les poupees : renvoie les tirs du joueur et le blesse ; Alice tire a l'abri
    for (u16 i = 0; i < 2; i++) if (pup[i].dead || pup[i].x != pup[i].tx || pup[i].y != pup[i].ty) return;
    u16 b = ++beamF; if (b < 16) return;
    if (b < 32) { if (b == 16) beamLen += 32; shield = 1; return; }
    if (b < 64) { shield = 2; return; }
    if (b == 64) se(SE_CHARGE);
    shield = 3; if (b < 80) return;
    s16 x = PX(pup[0].x), y = PX(pup[0].y); if (mirror(x + 37, y)) se(SE_PULSE);
    if ((u16)(px - x) < 75 && py - y > -3 && py - y < 3) touch = TRUE;
    if (!(bo.f & 15) && (u16)(bo.f & 255) < beamLen) { fireT(bo.x, bo.y - SP(8), 0x12, BG_STACK | BG_AIMED, 0, 32, 44, 0, 0, 8, 6); se(SE_KILL); }
}
static void aliceStart(void) { memset(&bo, 0, sizeof bo); bo.kind = B_ALICE; bo.x = SP(192); bo.y = SP(64); bo.hp = bo.hpMax = 9600; bo.hpEnd = 7400; bossPhase = 0; las.on = 0; shield = 0; memset(pup, 0, sizeof pup); }
static void aliceUpdate(void) {
    static const u8 pats[4][3] = {{0, 1, 2}, {1, 2, 4}, {2, 3, 4}, {3, 4, 5}};
    u16 f = ++bo.f;
    switch (bossPhase) {
    case 0: bossDamage(FALSE); if (f >= 128) { bossPhase = 1; bo.f = 0; gatherR = 0; se(SE_BOMB); } break;
    case 1: bossDamage(FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; } break;
    case 2:
        aliceGather(); aliceBurst(); bossDamage(TRUE);
        if (f == 128) { memset(pup, 0, sizeof pup); for (u16 i = 0; i < 2; i++) { pup[i].on = 1; pup[i].hp = 500; pup[i].x = pup[i].tx = SP(-64); } pup[0].angle = 0x60; pup[1].angle = 0x20; pupR = SP(256); }
        if (f > 128) { pupSpiral(); if (!pupR) { bossPhase = 3; bo.f = 0; bo.mode = 0; bo.seen = 0; grp = 0; beamLen = 160; bo.pat = A_STAY; } }
        break;
    case 3: case 6: case 9: case 12: {
        bool to = FALSE;
        if (!bo.mode) {
            if (f >= 8) { bool e = flystep(f - 8); bo.pat = e ? A_STAY : bo.pat == LEFTP ? A_LEFT : A_RIGHT; if (e) { bo.mode = 1; bo.f = 0; to = ++bo.seen >= 24; bo.side = pats[grp][random() % 3]; } }
        } else alicePattern();
        bossDamage(TRUE);
        if (to || bo.hp <= bo.hpEnd) {
            phaseWon(to, 7); clearBullets();
            nextPhase(bossPhase >= 11 ? 0 : bo.hpEnd - 2200, ET_NW_SE); grp++; beamF = 0;
        }
        break; }
    case 4: case 7: case 10: pupPlace(128, 256, 128, P_NONE, TRUE); if (aliceTo()) { bo.f = 0; bossPhase++; } bossDamage(TRUE); break;
    case 5: case 8: case 11:
        pupPlace(128, 256, 128, P_NONE, TRUE); aliceShield(); bossDamage(TRUE);
        if (f >= 600) { bonusUnits(5, 1000, bo.x, bo.y); clearBullets(); explSmall(bo.x, bo.y, ET_NW_SE); bossPhase++; bo.f = 0; bo.mode = 0; shield = 0; pupPlace(320, 64, 96, P_STACK, FALSE); pup[0].f = pup[1].f = 0; }
        break;
    case 13: pupPlace(64, 320, 128, P_BASE, TRUE); if (aliceTo()) { bo.f = 0; bossPhase++; } bossDamage(TRUE); break;
    case 14:
        pupPlace(64, 320, 128, P_BASE, FALSE); if (!(f & 31)) { fireT(bo.x, bo.y - SP(8), 0x10, BG_SPREAD, 0x40, 32, 84, 13, 10, 0, 0); se(SE_KILL); }
        bossDamage(TRUE); if (bo.hp <= 0 || f >= 1000) { memset(pup, 0, sizeof pup); bossEnd(); }
        break;
    default: bossDying(A_GATHER);
    }
    if (bossPhase >= 3 && !bo.dying) pupUpdate();
}
static void dots(s16 x, s16 y, u16 r, u16 n, u8 a) { for (u16 s = 256 / n; n--; a += s) { s16 dx, dy; vel(&dx, &dy, a, r); spr(x + dx - 4, y + dy - 4, SZ(1, 1), TA(2, T_DOT)); } }
static void drawMirror(void) {                  // avant le bouclier, devant les poupees : un cercle autour de chacune, une image sur deux, puis un disque blanc qui se ferme
    static u8 cur = 0xFF; if (!shield || shield > 2 || !fxOk) { cur = 0xFF; return; }
    u16 k = shield == 1 ? 0 : 1 + ((beamF - 32) >> 1), t = TA(2, T_MIR); if (k > 16) k = 16;
    u16 n = miroir_off[k + 1] - miroir_off[k]; if (k != cur) { cur = k; DMA_queueDma(DMA_VRAM, (void*)(miroir_tiles + miroir_off[k] * 8), T_MIR * 32, n * 16, 2); }
    if (!k && !(frame & 1)) return;
    for (u16 i = 0; i < 2; i++) {
        s16 x = PX(pup[i].x), y = PX(pup[i].y); if (n < 25) { quad4(x, y, n == 16 ? 4 : n == 9 ? 3 : n == 4 ? 2 : 1, t); continue; }
        quad4(x, y, 4, t); for (u16 q = 0; q < 4; q++) { u16 f = (q & 1 ? 0x800 : 0) | (q & 2 ? 0x1000 : 0); s16 X = q & 1 ? x - 40 : x + 32, Y = q & 2 ? y - 40 : y + 32; spr(X, q & 2 ? y - 32 : y, SZ(1, 4), (t + 16) | f); spr(q & 1 ? x - 32 : x, Y, SZ(4, 1), (t + 20) | f); spr(X, Y, SZ(1, 1), (t + 24) | f); }
    }
}
static void drawPups(void) {
    if (bo.kind != B_ALICE) return;
    drawMirror();
    u16 b = stageT & 31; s16 bob = (b < 16 ? b : 32 - b) >> 2, x0 = PX(pup[0].x), y0 = PX(pup[0].y);
    for (Pup* p = pup; p < pup + 2; p++) {
        if (!p->on || p->dead) continue;
        s16 x = PX(p->x), y = PX(p->y);
        spr(x - 12, y - 12 + bob, SZ(3, 3), TA(2, T_ENEMY + (p->pat + (frame & 1)) * 9) | SILH(p->hurt));
        if (bossPhase >= 3 && p->f >= 16 && p->f < 32 && p->fn < P_WAIT && p->x == p->tx && p->y == p->ty) dots(x, y, (32 - p->f) * 2, 6, p->f * 4);
    }
    if (shield == 3) { u16 t = TA(2, T_ENEMY + 54 + (beamF < 71 ? 0 : beamF < 79 ? 20 : 40)); spr(x0 - 3, y0 - 8, SZ(4, 2), t); spr(x0 + 29, y0 - 8, SZ(4, 2), t + 8); spr(x0 + 61, y0 - 8, SZ(2, 2), t + 16); }
}
// ------------------------------------------------------------------ niveau 4 : mini-boss, Mai et Yuki ensemble (bo = Mai, b2 = Yuki), puis la survivante seule (bo)
static void mid4Start(void) { memset(&bo, 0, sizeof bo); bo.kind = B_MID4; bo.x = SP(192); bo.y = SP(-32); bo.hp = bo.hpMax = 1100; bossPhase = 0; }
static void mid4Update(void) {
    static s16 x0; static u8 a, v; u16 f = ++bo.f;
    if (!bossPhase) { bo.y += 8; bossDamage(FALSE); if (f >= 192) { bossPhase = 1; bo.f = 0; bo.mode = 1; bo.side = 1; } return; }
    if (!bo.mode) {                                 // se dedouble en vibrant, change de place, se reforme ; intouchable pendant ce temps
        s16 s = f - 16;
        if (s == 0) { bo.side = 0; se(SE_BOMB); x0 = bo.x; }
        if (s == 32) { x0 = SP(64) + random() % SP(256); bo.y = SP(64) + random() % SP(32); }
        else if (s >= 64) { bo.x = x0; bo.side = 1; bo.f = 0; bo.mode = ++bo.seen % 3 + 1; if (bo.seen >= 16) { midEnd(I_BOMB); return; } }
        else if (s >= 0) { if (s > 32) s = 64 - s; if (s > 20) s = 20 + ((s - 20) >> 1); bo.x = stageT & 1 ? x0 + s * 32 : x0 - s * 32; }
    } else {
        if (f == 16) { se(SE_CHARGE); bo.pat = 4; v = 16; if (bo.mode == 3) a = 0x20; }
        if (f >= 48 && f <= 80 && !(f & 3)) {
            if (bo.mode == 1) { if (!(f & 7)) {
                    if (clearT > 16) score += mulu(rndN(7), 400); else if (!clearT) for (u16 i = 0; i < 4; i++) {
                        s16 x = T106(bo.x + (random() % SP(48)) - SP(24)) + FX(4), y = T106(bo.y + (random() % SP(48)) - SP(32)) + FX(4);
                        fogOpen(x, y, 2, i & 1 ? DIRK(V_BLUE) : pellet); for (u16 j = rndN(7); j--;) addBullet(x, y, rnd(), 8 + i * 16 + (rnd() & 31), i & 1 ? DIRK(V_BLUE) : pellet, i < 4);
                        fogClose();
                    }
                    se(SE_BLAST);
                }
            } else if (bo.mode == 2) { fireT(bo.x, bo.y, f & 7 ? 0 : 2, BG_RING, a, f & 7 ? 40 : 56, 84, 16, 0, 0, 0); a += 4; se(SE_KILL); }
            else { fireT(bo.x, bo.y, 0x12, BG_SPREAD_STACK | BG_AIMED, a, v, 44, 3, 8, 4, 4); v += 12; a -= 8; se(SE_BLAST); }
        }
        if (f >= 96) { bo.pat = 0; bo.f = 0; bo.mode = 0; }
    }
    bo.hurt = 1; if (bo.side) bossDamage(TRUE);     // dedouble : silhouette blanche
    if (bo.hp <= 0) midEnd(I_BOMB);
}
// --- rubans a tete chercheuse du duo : ils freinent, puis accelerent en se tournant d'un cran par image vers le joueur
#define NR 7
typedef struct { u8 on, a, spd, h, col; s16 x, y, vx, vy; s16 nx[16], ny[16]; u16 sx[16], sy[16], st[16]; } Rib;      // maillons : position pour la collision, puis sprite tout pret (x, y, tuile)
static Rib rib[NR];
static void ribPut(Rib* r, u16 h) {              // le maillon h prend la place de la tete
    u16 i = ((r->a + 4) & 127) >> 3; r->nx[h] = r->x; r->ny[h] = r->y; r->sx[h] = PX(r->x) - 12; r->sy[h] = PX(r->y) - 12;
    r->st[h] = TA(2, T_ENEMY + r->col * 81) + (i > 8 ? 0x800 | (16 - i) * 9 : i * 9);
}
static void ribAdd(s16 x, s16 y, u8 turn, u8 col) {
    for (Rib* r = rib; r < rib + NR; r++) if (!r->on) {
        r->on = 1; r->a = aim(T106(x), T106(y)) + turn; r->spd = 32; r->h = 0; r->col = col; r->x = x; r->y = y; vel(&r->vx, &r->vy, r->a, 32);
        for (u16 i = 0; i < 16; i++) ribPut(r, i); break;
    }
    se(SE_BLAST);
}
static void ribUpdate(void) {
    s16 qx = mul16(px, 7022) >> 8, qy = mul16(py, 7022) >> 8;           // joueur en unites PC-98
    for (Rib* r = rib; r < rib + NR; r++) {
        if (!r->on) continue;
        u16 h = r->h = (r->h + 1) & 15, l = (h + 1) & 15; ribPut(r, h);
        if ((u16)(r->nx[l] + SP(16)) >= SP(416) || (u16)(r->ny[l] + SP(16)) >= SP(400)) { r->on = 0; continue; }
        for (u16 i = frame & 1; i < 16; i += 2) if ((u16)(r->nx[i] - qx + SP(6)) < SP(12) && (u16)(r->ny[i] - qy + SP(6)) < SP(12)) { touch = TRUE; break; }
        r->x += r->vx; r->y += r->vy;
        if ((u16)(r->x - qx + SP(8)) < SP(16) && (u16)(r->y - qy + SP(8)) < SP(16)) touch = TRUE;
        if (r->on == 1) { if (--r->spd <= 4) r->on = 2; } else if (r->spd < 240) r->spd += 1 + (stageT & 1);
        u8 g = aim(T106(r->x), T106(r->y)); s8 d = g - r->a; if (d <= 2 && d >= -2) r->a = g; else r->a += d > 0 ? 1 : -1;
        vel(&r->vx, &r->vy, r->a, r->spd);
    }
}
static void ribHead(const Rib* r) { u16 i = ((r->a + 4) & 127) >> 3; spr(PX(r->x) - 12, PX(r->y) - 12, SZ(3, 3), TA(2, T_ENEMY + r->col * 81) + (i > 8 ? 0x800 | (16 - i) * 9 : i * 9)); }
static __attribute__((noinline, optimize("O2"))) void ribDraw(const Rib* r, u16 st) {      // la tete, puis un maillon sur st
    ribHead(r); VDPSprite* o = sp; u16 n = spi;
    for (s16 k = r->h - (st == 2 ? 1 : 3), e = r->h - 16; k > e && n < 80; k -= st) {
        u16 i = k & 15, x = r->sx[i], y = r->sy[i]; if ((u16)(x + 31) >= PF + 39 || (u16)(y + 47) >= 224 + 47) continue;
        o->y = y + 128; ((u16*)o)[1] = SZ(3, 3) << 8 | ++n; o->attribut = r->st[i]; o->x = x + 128; o++;
    }
    sp = o; spi = n;
}
// --- boules de neige (destructibles, eclatent en boulettes) et de feu (indestructibles) des combats seuls
#define NBL 40
typedef struct { u8 on, fire, age, hurt; s16 x, y, vx, vy, hp; } Ball; static u8 orb3;      // orb3 : des boules de Shinki apparaissent
static Ball ball[NBL]; static Tmpl rev;           // rev : tir de represailles d'une boule de neige detruite
static void ballAdd(u8 a, u8 speed, s16 hp) {      // partent aussi pendant un effacement, comme dans TH05
    speed = tune(speed); for (Ball* b = ball; b < ball + NBL; b++) if (!b->on) { b->on = 1; b->fire = !hp; b->age = 0; b->hurt = 0; b->hp = hp; b->x = bo.x; b->y = bo.y; vel(&b->vx, &b->vy, a, speed); return; }
}
static s16 rowLo[8], rowHi[8];                  // etendue en x des tirs de chaque bande de 32 pixels, pour ecarter d'un coup la plupart des boules
static void rowSpan(void) { for (u16 k = 0; k < 8; k++) { s16 lo = 32767, hi = -32768; for (const Shot* s = row[k]; s; s = s->next) { const s16 x = s->x; if (x < lo) lo = x; if (x > hi) hi = x; } rowLo[k] = lo; rowHi[k] = hi; } }
static u16 ballShots(s16 x, s16 y) {            // hitShots(x, y, 5, 5), sans parcourir les tirs quand aucun n'est assez pres
    s16 ry = shotHalf ? chr == MIMA ? 11 : 9 : 5, k = (y - ry + 4) >> 5, e = (y + ry + 4) >> 5; if (k < 0) k = 0; if (e > 7) e = 7; if (k > e) return 0;
    const s16 a = FX(x - 1), b = a + FX(10); if ((rowHi[k] < a || rowLo[k] > b) && (rowHi[e] < a || rowLo[e] > b)) return 0;
    return hitShots(x, y, 5, 5);
}
static __attribute__((noinline, optimize("O2"))) void ballUpdate(void) {
    bool vu = FALSE; for (Ball* b = ball; b < ball + NBL; b++) {
        if (!b->on) continue;
        b->age++; b->x += b->vx; b->y += b->vy;
        if ((u16)(b->x + SP(16)) >= SP(416) || (u16)(b->y + SP(16)) >= SP(400)) { b->on = 0; continue; }
        if (b->on == 2) { if (b->age >= 16) b->on = 0; continue; }
        s16 x = PX(b->x), y = PX(b->y), dx = x - px, dy = y - py; if (dx > -5 && dx < 5 && dy > -5 && dy < 5) touch = TRUE;
        if (!vu) { vu = TRUE; rowSpan(); }
        u16 d = ballShots(x, y); if (bombT) d += bombHits(x, y, 5, 5); b->hurt = 0; if (!d) continue; if (chr == YUUKA) d = divu((u32)d << 2, 5); PTS(d); if (!d) continue;
        if (b->fire) { se(SE_CLANK); continue; }
        b->hurt = 1; b->hp -= d; se(SE_HIT);
        if (b->hp < 0) { b->on = 2; b->age = 0; b->vx >>= 2; b->vy >>= 2; score += 5500; se(SE_KILL); if (b->y <= SP(240)) shoot(&rev, b->x, b->y, FALSE); }
    }
}
static void lasGrow(bool up) { if (up) { if (las.w < 8) las.w++; } else if (las.w) las.w--; }
// --- le duo : bo mene la danse (images, modes) ; les deux motifs tirent en meme temps
enum { D_STILL = 0, D_RIGHT, D_LEFT, D_GATHER, D_SHOOT, W_STILL = 8, W_RIGHT, W_LEFT, W_SHOOT = 12 };      // images ; W_ : ailes ou aura des combats seuls
static u8 fnA, fnB, loser; static u16 dlgBase;
static bool maiDuo(u16 f) {
    static u8 a; static s8 d; s16 x = bo.x, y = bo.y - SP(8);
    switch (fnA) {
    case 0: if (f % 6 == 0) { fireT(x, y, 0x12, BG_STACK | BG_AIMED, (rnd() & 63) - 32, 16 + (rnd() & 31), 47, 0, 0, 2, 6); se(SE_KILL); } return f >= 128;
    case 1: if (f == 48) a = -16; if (!(f & 3)) { fireT(x, y, 0x12 | FIXV, BG_SPREAD, a, 50, 0, 5, 10, 0, 0); a += 5; se(SE_KILL); } return f >= 160;
    case 2: if (f == 48) {                          // eventail qui s'arrete puis repart vers le joueur
            s16 bx = T106(x) + FX(4), by = T106(y) + FX(4); u16 n = RK(14, 16, 16, 18); u8 q = aim(T106(x), T106(y)) - (n - 1) * 4; se(SE_KILL);
            if (!clearT) { fogOpen(bx, by, 2, DIRK(V_BLUE)); for (u16 i = 0; i < n; i++, q += 8) addTurnK(bx, by, q, 60, 0, DIRK(V_BLUE), 5 | FIXV); fogClose(); }
        } return f >= 96;
    case 3: if (!(f & 7)) { fireT(x, y, 0x12, BG_SPREAD, 0x40, 64, 46, 8, 12, 0, 0); se(SE_KILL); } return f >= 128;
    case 4:                                         // laser qui suit lentement le joueur
        if (f == 48) { las.on = 1; las.end = lasFz = 0; las.n = 1; las.w = lasFz = 0; las.a[0] = aim(T106(bo.x), T106(bo.y)); se(SE_LASER); }
        if (f == 80) se(SE_LASER_ON);
        if (f >= 80) lasGrow(TRUE);
        if (!(f & 3) && ((f >= 80 && f < 144) || !(f & 7))) { s8 q = aim(T106(bo.x), T106(bo.y)) - las.a[0]; las.a[0] += sgn(q); }
        if (f >= 160) { lasStop(); return TRUE; } return FALSE;
    case 5: if (f == 48) { a = 0x20; d = -4; }
        if (!(f & 3)) { fireT(x, y, 0x10, BG_RING, a, 38, 46, 4, 0, 0, 0); a += d; if (!(f & 15)) { a -= (rnd() & 7) + 16; d = -d; } se(SE_KILL); } return f >= 256;
    default: if (f == 48 || f == 96) ribAdd(bo.x, bo.y, bo.x < b2.x ? 0x40 : -0x40, 0); return f >= 128;
    }
}
static void yukiDuo(u16 f) {
    static u8 a; static s8 d; s16 x = b2.x, y = b2.y - SP(8);
    switch (fnB) {
    case 0: if (!(f & 15)) fireT(x, y, 0x10, BG_SPREAD | BG_AIMED, (rnd() & 63) - 32, 16 + (rnd() & 31), 50, 7, 5, 0, 0); break;
    case 1: if (!(f & 15)) fireT(x, y, 0x10, BG_STACK | BG_AIMED, 0, 32, 50, 0, 0, 8, 4); break;
    case 2: if (!(f & 15)) fireT(x, y, 0x10, BG_RING, rnd(), 40, 50, 32, 0, 0, 0); break;
    case 3: if (!(f & 7)) fireT(x, y, 0x12, BG_SPREAD, 0x40, 64, 50, 8, 12, 0, 0); break;
    case 4: if (!(f & 1)) fireT(x, y, 0x10, BG_SPREAD, rnd(), 24 + (rnd() & 31), 0, 2, 2, 0, 0); break;
    case 5: if (!(f & 7)) fireT(x, y, 0x10, BG_STACK | BG_AIMED, 0, 32, 48, 0, 0, 8, 6); break;
    case 6: if (f == 48) { a = 0; d = 4; }
        if (!(f & 3)) { fireT(x, y, 0x10, BG_RING, a, 38, 50, 4, 0, 0, 0); a += d; if (!(f & 15)) { a += (rnd() & 7) + 16; d = -d; } } break;
    default: if (f == 48 || f == 96) ribAdd(b2.x, b2.y, bo.x >= b2.x ? 0x40 : -0x40, 1);
    }
}
static bool duoFly(s16 f) {
    if (f < 0) return FALSE;
    bool e = flyB(&b2, f, 100, 48); flyB(&bo, f, 100, 48);
    bo.pat = e ? D_STILL : bo.pat == LEFTP ? D_LEFT : D_RIGHT; b2.pat = e ? D_STILL : b2.pat == LEFTP ? D_LEFT : D_RIGHT; return e;
}
static u16 curB2;
static void duoStart(void) {
    memset(&bo, 0, sizeof bo); bo.kind = B_DUO; bo.x = SP(96); bo.y = SP(64); bo.hp = 4500; b2 = bo; b2.x = SP(288); bo.hpMax = 9000;
    bossPhase = 0; las.on = 0; loser = 0; curB2 = 0xFFFF; memset(rib, 0, sizeof rib); memset(ball, 0, sizeof ball);
}
static bool dialog(const Page* p, const u8* mus); static const Page* dlgPage(u16 k); static void bossTiles(void);
static u16 curSara;
static void soloStart(void) {                       // la survivante parle, change de musique et se bat seule
    if (!loser) bo = b2;
    bo.kind = loser ? B_MAI : B_YUKI; bo.hp = bo.hpMax = loser ? 7800 : 7900; bo.hpEnd = loser ? 5800 : 4600; bo.f = 0; bo.mode = bo.seen = bo.pat = bo.hurt = 0;
    bossPhase = 0; curSara = 0xFFFF; memset(rib, 0, sizeof rib); dlgBase = loser ? 16 : 8; hard(); XGM2_stop(); bossTiles(); dialog(dlgPage(dlgBase + chr * 2), loser ? mus_mai : mus_yuki);
}
static void duoUpdate(void) {
    static const u8 C[4] = {2, 4, 5, 0}, D[4] = {6, 1, 5, 5}, E[4] = {7, 6, 6, 1};
    u16 f = ++bo.f; u8 end = 0;
    switch (bossPhase) {
    case 0: hurtBoss(&bo, FALSE); hurtBoss(&b2, FALSE); if (f >= 128) { bossPhase = 1; bo.f = 0; gatherR = 0; se(SE_BOMB); } break;
    case 1: hurtBoss(&bo, FALSE); hurtBoss(&b2, FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; bo.mode = 1; bo.seen = 0; fnA = fnB = 0; } break;
    case 2:
        if (!bo.mode) {
            bool sw = bo.seen == 9 || bo.seen == 14;    // changement de serie de motifs
            if (sw && f == 16) { clearBullets(); explSmall(bo.x, bo.y, ET_NW_SE); explSmall(b2.x, b2.y, ET_SW_NE); }
            if (duoFly(f - (sw ? 64 : 16))) {
                bo.f = 0; bo.mode = 1; u8 s = ++bo.seen, k = s & 3;
                if (s < 10) fnA = fnB = k; else if (s < 15) { fnA = 4; fnB = C[k]; } else if (s < 36) { fnA = D[k]; fnB = E[k]; } else end = 1;
            }
        } else if (f < 48) { gatherR = f >= 24 ? (48 - f) * 2 : 0; bo.pat = b2.pat = D_GATHER; if (f == 32) se(SE_CHARGE); }
        else {
            gatherR = 0; bo.pat = b2.pat = D_SHOOT;
            if (maiDuo(f)) { bo.f = 0; bo.mode = 0; bo.pat = b2.pat = D_STILL; } else yukiDuo(f);      // Mai d'abord : a la derniere image, Yuki ne tire plus
        }
        s16 sum = bo.hp + b2.hp;
        if ((sum < 5500 && bo.seen < 9) || (sum < 2250 && bo.seen < 14)) { bo.seen = sum < 2250 ? 14 : 9; bo.mode = 0; bo.f = 0; gatherR = 0; if (las.on) { lasFz = 1; lfx = bo.x; lfy = bo.y; } }      // TH05 n'arrete pas le laser de Mai : il reste fige jusqu'a la fin du duo
        if (lasFz && las.w && !las.end) lasGrow(TRUE);
        hurtBoss(&bo, TRUE); hurtBoss(&b2, TRUE);
        if (!end) end = bo.hp <= 0 ? 1 : b2.hp <= 0 ? 2 : 0;
        if (end) { loser = end - 1; bossPhase = 3; bo.f = 0; bo.mode = 0; lasStop(); gatherR = 0; bo.hurt = b2.hurt = 0; }
        break;
    case 3: {
        Boss* b = loser ? &b2 : &bo;
        if (f == 16) explSmall(b->x, b->y, ET_VERT);
        if (f >= 32) { bossPhase = 4; bo.f = 0; bo.pat = b2.pat = D_STILL; if (bo.hp <= 0 || b2.hp <= 0) zap(FALSE); memset(rib, 0, sizeof rib); explBig(b->x, b->y); inv = 255; bgStage(); }
        break; }
    default: {
        blast = 1 + (f >> 3); if (f >= 64) { slowMo = blast = 0; soloStart(); } }
        return;
    }
    ribUpdate();
}
// --- combats seuls. Motifs 0-6 : Yuki ; 10-16 : Mai
static bool soloFly(s16 f) { if (f < 0) return FALSE; bool e = flystep(f); bo.pat = e ? W_STILL : bo.pat == LEFTP ? W_LEFT : W_RIGHT; return e; }
static bool soloTo(s16 x, s16 y) { bool l = bo.x > x, a = toward(&bo.x, x, 4, 2), b = toward(&bo.y, y, 4, 1); bo.pat = l ? W_LEFT : W_RIGHT; if (a && b) { bo.pat = W_STILL; return TRUE; } return FALSE; }
static u8 s13, s14, s15; static s8 s11; static u8 s10;     // variables d'etat, memes numeros que l'original
static bool yukiSolo(u16 f) {
    static u8 a, ba; s16 x = bo.x, y = bo.y; bool mv = bo.seen >= 2 && f >= 64;
    switch (fnA) {
    case 0:                                         // spirale a 6 branches, qui s'inverse
        if (f == 48) { s15 = rnd(); s14 = 1; bo.pat = W_SHOOT; }
        if (f <= 48) return FALSE;
        if (!(f & 1)) { fireT(x, y, 0x10, BG_RING, s15, 54, 50, 5 + rank, 0, 0, 0); s15 += s14; se(SE_KILL); }
        if (!(f & 15)) s15 += s14 * 12;
        if (f == 160) s14 = -s14;
        if (f >= 256) return TRUE;
        if (mv) soloFly(f & 63); return FALSE;
    case 1:
        if (f == 8) { a = 0x80; bo.pat = W_SHOOT; }
        if (f <= 8) return FALSE;
        if (f % 3 == 0) { u8 v = 8 + (rnd() & 31), n = rnd() & 7; fireT(x, y, 0x12, BG_SPREAD, a, v, 48, n, 6, 0, 0); a += 9; se(SE_KILL); }
        if (f >= 256) return TRUE;
        if (mv) soloFly(f & 63); return FALSE;
    case 2:
        if (f == 8) bo.pat = W_SHOOT;
        if (f > 8 && !(f & 15)) { fireT(x, y, 0x12, BG_RING, rnd(), 32 + (rnd() & 31), 0, 24, 0, 0, 0); se(SE_BLAST); }
        if (f >= 160) return TRUE;
        if (mv) soloFly((s16)(f & 63) - 32); return FALSE;
    case 3:
        if (f < 32) { gatherR = f >= 16 ? (32 - f) * 2 : 0; bo.pat = W_SHOOT; return FALSE; }
        gatherR = 0;
        if (!(f & 31)) { fireT(x, y, 0x12, BG_SPREAD | BG_AIMED, 0, 16 + (rnd() & 31), 48, 5, 12, 0, 0); ba = aim(T106(x), T106(y)) - 24; for (u16 i = 0; i < 5; i++, ba += 12) ballAdd(ba, 64, 0); se(SE_BLAST); }
        if (f >= 160) return TRUE;
        if (mv) soloFly((s16)(f & 63) - 32); return FALSE;
    case 4:                                         // croix de boules de feu
        if (f < 32) { gatherR = f >= 16 ? (32 - f) * 2 : 0; bo.pat = W_SHOOT; return FALSE; }
        gatherR = 0; if (f == 32) se(SE_BLAST);
        if (!(f & 3)) { for (u16 i = 0; i < 4; i++) ballAdd(ba + (i << 6), 32, 0); ba += s13; }
        if (f >= 64) { s13 = -s13; return TRUE; } return FALSE;
    case 5:                                         // balayage de rayons
        if (f == 24) bo.pat = W_SHOOT;
        if (f <= 24) return FALSE;
        if (!(f & 1)) { fireT(x, y, 0x12, BG_STACK, s15, 32, 84, 0, 0, 6, 8); s15 += s14; se(SE_BLAST); }
        if (f >= 64) { s14 = -s14; s15 = s14 < 0x7F ? 0x10 : 0x70; return TRUE; }
        if (bo.seen > 2) soloFly((s16)(f & 63) - 25); return FALSE;
    default:                                        // boulettes au hasard qui accelerent
        if (f == 8) bo.pat = W_SHOOT;
        if (f > 8 && !(f & 3) && !clearT) { s16 bx = T106(x) + FX(4), by = T106(y) + FX(4); for (u16 i = 4 + rank * 2; i--;) addTurnK(bx, by, rnd(), 32, 0, DIRK(V_RED), 3); }
        if (f >= 128) soloFly(f < 320 ? (s16)(f & 63) - 32 : f & 63); return FALSE;
    }
}
static void vees(s16 x, s16 y, u8 pat) { for (u16 i = 0, d = 12, v = 48; i < 8; i++, d += 8, v += 6) fireT(x, y, 0x10 | RAW, BG_SPREAD, 0x40, v, pat, 2, d, 0, 0); se(SE_KILL); }     // 8 paires en V
static void revenge(u8 g, u8 pat, u8 n, u8 v) { rev = (Tmpl){0x10 | RAW, g, 0, v, pat, n, 0, 0, 0, 0, 0}; }
static bool maiSolo(u16 f) {
    static u8 a; static s8 turn; s16 x = bo.x, y = bo.y, bx = T106(x) + FX(4), by = T106(y) + FX(4); bool mv = bo.seen >= 2 && f >= 64;
    if (f == 32 && fnA != 16) bo.pat = W_SHOOT;
    switch (fnA) {
    case 10: if (f > 32 && !(f & 15)) vees(x, y, 46); if (f >= 160) return TRUE; break;
    case 11: if (f == 32) a = 0x60;                 // colonnes qui s'arretent et repartent a angle droit
        if (f > 32 && !(f & 15)) { bool m = (f & 31) != 0; if (!clearT) for (u16 i = 0, v = 32; i < 4 + rank; i++, v += 16) addTurnK(bx, by, m ? 0x80 - a : a, v, m ? 0x40 : -0x40, DIRK(V_BLUE), 1 | FIXV); a += 9; se(SE_KILL); }
        if (f >= 192) return TRUE; break;
    case 13: if (f > 32 && !(f & 15)) {
            vees(x, y, 45); revenge(BG_RANDOM, 0, 3, 32);
            if (!(f & 31)) { u8 q = aim(T106(x), T106(y)); ballAdd(q + 32, 48, 24); ballAdd(q, 48, 24); ballAdd(q - 32, 48, 24); }
        } if (f >= 224) return TRUE; break;
    case 14: if (f == 32) turn = -0x4A;
        if (f > 32 && !(f & 15)) {
            if (!clearT) for (u16 i = 0; i < 4; i++) { u8 q = i & 1 ? 4 : -4, v = i & 2 ? 56 : 48; addTurnK(bx, by, 0x80 + q, v, turn, DIRK(V_BLUE), 1 | FIXV); addTurnK(bx, by, q, v, -turn, DIRK(V_BLUE), 1 | FIXV); }
            turn += 8; se(SE_KILL);
        } if (f >= 192) return TRUE; break;
    case 15:                                        // rideau de boules de neige
        if (f > 32 && f <= 128 && !(f & 3)) { revenge(BG_RANDOM_SPEED, 46, 8, 24); ballAdd(s10, 28, 6); s10 += s11; se(SE_KILL); }
        if (f > 128) { s11 = -s11; s10 = s11 >= 0 ? 0 : 0x80; return TRUE; } return FALSE;
    default:                                        // 4 lasers fixes et colonnes qui rebondissent
        if (f == 16) { bo.pat = W_SHOOT; u8 k = 16 + (rnd() & 15); las.on = 1; las.end = lasFz = 0; las.n = 4; las.w = 0; las.a[0] = 64 - k - (k >> 1); for (u16 i = 1; i < 4; i++) las.a[i] = las.a[i - 1] + k; s13 = -8; se(SE_LASER); }
        if (f == 48) se(SE_LASER_ON);
        if (f >= 48) { lasGrow(f < 106); if (!las.w) las.on = 0; }
        if (f > 32 && f <= 128 && !(f & 7)) {
            if (!clearT) for (u16 i = 0, v = 24; i < 8; i++, v += 6) { addTurnK(bx, by, s13, v, 0, DIRK(V_BLUE), 2); addTurnK(bx, by, 0x80 - s13, v, 0, DIRK(V_BLUE), 2); }
            s13 += 8; if (s13 > 0x30) s13 = -8; revenge(BG_RANDOM_SPEED, 46, 6, 24); se(SE_KILL);
        }
        if (f > 128) { las.on = 0; return TRUE; } return FALSE;
    }
    if (mv) soloFly(f & 63);
    return FALSE;
}
static void maiLasers(void) {                       // 6 lasers en etoile qui tournent, s'arretent, frappent et repartent
    static s16 w, acc; static s8 dir; static u8 sub, n, a; u16 f = bo.f; s16 x = bo.x, y = bo.y;
    if (f == 32) { u8 q = rnd(); las.on = 1; las.end = lasFz = 0; las.n = 5 + rank; las.w = 0; for (u16 i = 0; i < las.n; i++) las.a[i] = q + ((i << 8) / las.n); acc = 0; w = 1; dir = 1; n = 0; sub = 0; bo.pat = W_SHOOT; se(SE_LASER); }
    if (f <= 32) return;
    u16 t = (f - 32) & 255;
    if (t == 160) se(SE_LASER_ON);
    lasGrow(t >= 160 && t < 212); if (t == 180) dir = -dir;
    if (t <= 112) { w += stageT & 1; if (w > 128) w = 128; }
    else if (t <= 192) { w -= 2; if (w < 0) w = 0; }
    else { w += stageT & 1; if (t > 212 && !(random() & 31)) bo.f += 255 - t; }
    if (!t) { sub = n % 3; n++; a = sub == 2 ? 0x80 : 0; }
    if (f >= 288) {
        if (t <= 128) switch (sub) {
            case 0: if (!(t & 3)) { fireT(x, y, 0x12, BG_SPREAD, a, 48, 116, 3, 12, 0, 0); a += 6; } break;
            case 1: if (!(t & 15)) { fireT(x, y, 0x12, BG_RING, a, 48, 116, 24, 0, 0, 0); a++; } break;
            default: if (!(t & 15)) { revenge(BG_RANDOM, 0, rndN(4), 32); rev.spawn = 0x12 | RAW; ballAdd(a + 16, 48, 24); ballAdd(a, 48, 24); ballAdd(a - 16, 48, 24); a -= 12; }
            }
        if (f >= 544 && t <= 96) soloFly((s16)t - 32);
    }
    acc += w; if (acc >= 16) { s8 k = dir * (acc >> 4); acc &= 15; for (u16 i = 0; i < las.n; i++) las.a[i] += k; }
}
static void phaseEnd(bool to, s16 next) {
    if (!to && bo.hp > bo.hpEnd) return;
    phaseWon(to, 10);
    { static const u8 T[2][3] = {{ET_NW_SE, ET_HORIZ, ET_NW_SE}, {ET_NW_SE, ET_SW_NE, ET_HORIZ}}; lasStop(); nextPhase(next, T[bo.kind == B_YUKI][(bossPhase - 3) >> 1]); } bo.pat = W_STILL;
}
static void soloUpdate(void) {
    bool yu = bo.kind == B_YUKI, to = FALSE, go = FALSE; u16 f = ++bo.f;
    switch (bossPhase) {
    case 0: bossDamage(FALSE); if (f >= 64) { bossPhase = 1; bo.f = 0; se(SE_BOMB); } break;
    case 1: bossDamage(FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; bo.pat = W_STILL; } break;
    case 2: bossDamage(FALSE); if (soloTo(SP(192), SP(96))) { bossPhase = 3; bo.f = 0; bo.mode = 1; bo.seen = 0; fnA = yu ? 0 : 10; b2.x = bo.x; b2.y = bo.y + SP(16); se(SE_BLAST); circAdd(bo.x, bo.y, TRUE, 3); } break;
    case 4: case 6: case 8:
        bossDamage(TRUE); if (!soloTo(SP(192), !yu && bossPhase == 4 ? SP(128) : SP(96))) break;
        bo.f = 0; bo.mode = yu; fnA = ++bossPhase == 5 ? 2 : bossPhase == 7 ? 6 : 4; s14 = 8; s15 = 0x10; s13 = -8; s10 = 0x80; s11 = -4; break;
    case 3: case 5: case 7: case 9:
        if (!yu && bossPhase == 5) { maiLasers(); to = f >= 5000; }
        else if (yu && bossPhase == 7) { yukiSolo(f); to = f >= 2000; }
        else if (bo.mode) { if (yu ? yukiSolo(f) : maiSolo(f)) { bo.f = 0; bo.mode = 0; bo.pat = W_STILL; } }
        else {
            if (yu) go = bossPhase == 3 ? soloTo(b2.x, b2.y) : bossPhase == 5 ? soloTo(bo.x, SP(96)) : f >= 8; else go = soloFly((s16)f - (bossPhase == 9 ? 4 : 32));
            if (go) {
                bo.f = 0; bo.mode = 1; u8 s = ++bo.seen; b2.x = bo.x; b2.y = SP(96);
                if (yu) { to = s >= (bossPhase == 3 ? 12 : bossPhase == 5 ? 24 : 36); fnA = bossPhase == 9 ? (s % 5 ? 5 : 4) : bossPhase - 3 + (s & 1); }
                else { to = s >= (bossPhase == 9 ? 20 : 36); fnA = (bossPhase == 3 ? 10 : bossPhase == 7 ? 13 : 15) + (s & 1); }
            }
        }
        bossDamage(TRUE);
        if (bossPhase < 9) phaseEnd(to, bossPhase == 3 ? (yu ? 3200 : 2800) : bossPhase == 5 ? 1200 : 0);
        else if (to || bo.hp <= 0) { memset(ball, 0, sizeof ball); bossEnd(); return; }
        break;
    default: bossDying(W_STILL); return;
    }
    ballUpdate();
}
static void drawDuo(void) {                         // rubans, boules, anneau de concentration de Yuki
    u16 n = 0, st = 0; for (Rib* r = rib; r < rib + NR; r++) if (r->on) n++;
    if (n) st = n > 5 ? 3 : 2;                        // tete et 8 maillons, comme l'original ; 5 au-dela de cinq trainees, faute de sprites
    if (n) for (Rib* r = rib; r < rib + NR; r++) if (r->on) ribDraw(r, st);
    if (bo.kind == B_YUKI || bo.kind == B_MAI) for (Ball* b = ball; b < ball + NBL; b++) if (b->on)
        spr(PX(b->x) - 12, PX(b->y) - 12, SZ(3, 3), TA(2, T_ENEMY + (b->on == 2 ? 12 + (b->age >> 2) : (b->fire ? 4 : 0) + (b->hurt ? 8 : 0) + (b->age & 3)) * 9));
    if (bo.kind == B_SHINKI && fxOk && orb3) {                  // grosses boules : un disque blanc qui se resserre ; plus de cinq a la fois, une moitie par image
        static const u8 T[4] = {0, 16, 25, 34}, N[4] = {4, 3, 3, 2}; static u8 many; u8 c = 0;
        for (Ball* b = ball; b < ball + NBL; b++) if (b->on == 3 && (++c & 1 || many < 6 || (frame & 1)) && (!(c & 1) || many < 6 || !(frame & 1))) { u16 k = (b->age >> 2) & 3; quad4(PX(b->x), PX(b->y), N[k], TA(2, T_ORB + T[k])); }
        many = orb3 = c;
    }
    if (bo.kind == B_SHINKI) for (Ball* b = ball; b < ball + NBL; b++) if (b->on && !(b->on == 3 && fxOk)) spr(PX(b->x) - 12, PX(b->y) - 12, SZ(3, 3), TA(2, T_ENEMY + 81 + (b->on == 3 ? 7 - (b->age >> 2) : b->on == 2 ? 4 + (b->age >> 2) : b->fire) * 9));
}
// ------------------------------------------------------------------ niveau 5 : mini-boss, puis Yumeko et ses epees (b2 = Shinki, qui s'en va)
static void mid5Start(void) { memset(&bo, 0, sizeof bo); bo.kind = B_MID5; bo.x = SP(192); bo.y = SP(-32); bo.hp = bo.hpMax = 1550; bossPhase = 0; }
static void mid5Update(void) {
    static u8 a, rings; u16 f = ++bo.f; s16 x = bo.x, y = bo.y;
    if (!bossPhase) { bo.y += 8; bossDamage(FALSE); if (f >= 192) { bossPhase = 1; bo.f = 0; bo.mode = 1; bo.prev = 0; bo.seen = 0; } return; }
    if (!bo.mode) {                                 // un pas de cote : gauche, droite, droite, gauche
        if (f == 1) { bo.vx = bo.prev == 0 || bo.prev == 3 ? -SP(2) : SP(2); bo.prev = (bo.prev + 1) & 3; }
        bo.x += bo.vx;
        if (f >= 32) { bo.f = 0; bo.mode = 1; if (++bo.seen >= 16) { midEnd(I_1UP); return; } }
    } else if (f < 32) {
        gatherR = f >= 16 ? (32 - f) * 2 : 0; if (f == 16) se(SE_CHARGE);
        if (f == 20 || f == 24 || f == 28) bo.pat++;
        a = aim(T106(x), T106(y)); rings = 0;
    } else {
        u8 k = bo.seen % 3; gatherR = 0; if (bo.pat < 7 && !(f & 3)) bo.pat++;
        if (k == 0) { if (!(f & 3)) { fireT(x, y, 0x12 | RAW, BG_SPREAD, a, 88, 116, 13, 7, 0, 0); se(SE_KILL); } }
        else if (k == 1) { if (!(f & 3)) { fireT(x + (random() % SP(64)) - SP(32), y + (random() % SP(64)) - SP(32), 0x10 | RAW, BG_RING, rnd(), 32, 68, 11, 0, 0, 0); se(SE_KILL); } }
        else {                                      // eventail et 5 anneaux, un par image
            if (f == 32) { fireT(x, y, 0x12 | RAW, BG_SPREAD_STACK | BG_AIMED, 0, 32, 0, 5, 10, 5, 6); se(SE_BLAST); }
            else if (rings < 5) { fireT(x, y, 0x12 | RAW, BG_RING, a, 32 + rings * 4, 0, 26, 0, 0, 0); rings++; }
        }
        if (f >= (k == 2 ? 64 : 96)) { bo.f = 0; bo.mode = 0; bo.pat = 0; }
    }
    bossDamage(TRUE);
    if (bo.hp <= 0) { gatherR = 0; midEnd(I_1UP); }
}
// --- epees : tournoient sur place, puis filent dans leur direction. Images : 9 directions de 0 a 90 degres, le reste en miroir
#define NSW 60
typedef struct { u8 on, a, twirl, img; s16 x, y, vx, vy; } Sword;
static Sword sw[NSW]; static u16 swHi;           // rien a partir de cet indice
static void swordAdd(s16 x, s16 y, u8 a, u8 speed, u8 twirl) {
    if (clearT) return;
    for (Sword* s = sw; s < sw + NSW; s++) if (!s->on) { if (s - sw >= swHi) swHi = s - sw + 1; s->on = 1; s->a = a; s->twirl = twirl; s->img = ((a + 4) >> 3) & 31; s->x = x; s->y = y; vel(&s->vx, &s->vy, a, tune(speed)); circAdd(x, y, FALSE, 2); return; }
}
static void swordRandom(void) {                     // apparait n'importe ou en haut, vise le joueur a peu pres
    s16 y = random() % SP(96), x = random() % SP(352) + SP(16); swordAdd(x, y, aim(T106(x), T106(y)) + (rnd() & 31) - 15, 76, 32);
}
static void swordClear(void) { for (Sword* s = sw; s < sw + NSW; s++) if (s->on == 1) { s->on = 2; s->twirl = 0; s->vx >>= 1; s->vy >>= 1; } }
static void swordUpdate(void) {
    s16 qx = mul16(px, 7022) >> 8, qy = mul16(py, 7022) >> 8; if (clearT) swordClear();
    while (swHi && !sw[swHi - 1].on) swHi--;
    Sword* s = sw; for (u16 i = 0; i < swHi; i++, s++) {
        if (!s->on) continue;
        if (s->on == 2) { s->x += s->vx; s->y += s->vy; if (++s->twirl >= 16) s->on = 0; continue; }
        if (s->twirl) {
            if (--s->twirl) { s->img = (s->img + (i & 1 ? 30 : 2)) & 31; continue; }
            s->img = ((s->a + 4) >> 3) & 31; se(SE_KILL);
        }
        s->x += s->vx; s->y += s->vy;
        if ((u16)(s->x + SP(16)) >= SP(416) || (u16)(s->y + SP(16)) >= SP(400)) { s->on = 0; continue; }
        if ((u16)(s->x - qx + SP(7)) <= SP(14) && (u16)(s->y - qy + SP(7)) <= SP(14)) { touch = TRUE; }
    }
}
static void drawSwords(void) {
    if (bo.kind != B_YUMEKO) return;
#define A(i) (i) * 9
#define B(i) 0x800 | (16 - (i)) * 9
#define C(i) 0x1800 | ((i) - 16) * 9
#define D(i) 0x1000 | (32 - (i)) * 9
    static const u16 T[32] = {A(0), A(1), A(2), A(3), A(4), A(5), A(6), A(7), A(8), B(9), B(10), B(11), B(12), B(13), B(14), B(15), B(16), C(17), C(18), C(19), C(20), C(21), C(22), C(23), C(24), D(25), D(26), D(27), D(28), D(29), D(30), D(31)};
#undef A
#undef B
#undef C
#undef D
    for (Sword *s = sw, *const sE = sw + swHi; s < sE; s++) if (s->on) {
        u16 t = s->on == 2 ? (9 + (s->twirl >> 2)) * 9 : T[s->img];
        spr(PX(s->x) - 12, PX(s->y) - 12, SZ(3, 3), TA(2, T_ENEMY) + t);
    }
}
enum { Y_STAY = 0, Y_SHOOT = 4, Y_MOVE = 8, Y_SHINKI = 12 };
static void yumekoStart(void) {
    memset(&bo, 0, sizeof bo); bo.kind = B_YUMEKO; bo.y = SP(64); b2 = bo; bo.x = SP(96); b2.x = SP(192); b2.pat = Y_SHINKI; bo.hp = bo.hpMax = 8300; bo.hpEnd = 7500;
    bossPhase = 0; las.on = 0; curB2 = 0xFFFF; memset(sw, 0, sizeof sw);
}
static void yumAt(s16* x, s16* y, u8 a, u16 r) { s16 dx, dy; vel(&dx, &dy, a, r); *x = bo.x + dx; *y = bo.y + dy; }
static u8 fnY;
static bool yumFire(u16 f) {                        // un motif ; vrai quand il est fini
    static u8 a, aL, aR, len, itv, fast, dir; s16 x = bo.x, y = bo.y, qx, qy;
    if (fnY >= 1) {                                 // concentration avant le tir
        u16 g = fnY == 3 || fnY == 4 ? 0 : 16;
        if (f < g + 16) {
            gatherR = f >= g && f; if (f != g + (g ? 0 : 4)) return FALSE;
            bo.pat = Y_SHOOT; se(SE_CHARGE);
            switch (fnY) {
            case 2: case 5: fast = 0; len = 32; itv = fnY == 2 ? RK(20, 10, 6, 6) : RK(48, 32, 24, 24); break;
            case 3: s15 = 0x60; s14 = 0x40; break;
            case 4: s15 = 0x80; break;
            case 6: b2.y = random() % SP(32); s14 = 0; s13 = 0; s10 = 128; break;
            default: s14 = 0; s15 = 0;
            }
            return FALSE;
        }
        gatherR = 0;
    }
    switch (fnY) {
    case 0:                                         // demi-cercle d'epees
        if (f == 16) { bo.pat = Y_SHOOT; a = 0x70; dir = rnd() & 1; }
        if (f > 32 && !(f & 1)) { u8 q = dir ? 0x80 - a : a; yumAt(&qx, &qy, q, SP(48)); swordAdd(qx, qy, q, 80, 48); a -= 6; if (a <= 12) return TRUE; }
        return FALSE;
    case 1:
        if (!(f & 3)) { u8 q = rnd(); yumAt(&qx, &qy, q, random() % SP(32)); fireT(qx, qy, 0x13, BG_RING, q, 60, 48, 16, 0, 0, 0); se(SE_KILL); }
        return f >= 80;
    case 2: case 5: {                               // deux files de tirs droits sur le joueur, epees au hasard (et lasers projetes la seconde fois)
        u16 k = f & 63; u8 c = fnY == 2 ? 84 : 116;
        if (k < len && !(k & 1)) {
            qy = y - SP(16); if (!k) { aL = aim(T106(x - SP(32)), T106(qy)); aR = aim(T106(x + SP(32)), T106(qy)); }
            fireT(x - SP(32), qy, 0x12, BG_SINGLE, aL, 96, c, 0, 0, 0, 0); fireT(x + SP(32), qy, 0x12, BG_SINGLE, aR, 96, c, 0, 0, 0, 0); se(SE_KILL);
        }
        if (f % itv == 0) {
            if (fnY == 2) swordRandom();
            else {
                qx = SP(64) + random() % SP(256); if (!clearT) dartAdd(qx, SP(32), aim(T106(qx), T106(SP(32))), tune(100), 28, 13);
                se(SE_LASER_ON); swordRandom(); swordRandom();
            }
        }
        if (!fast && bo.hp - bo.hpEnd < (fnY == 2 ? 600 : 500)) { fast = 1; itv = fnY == 2 ? RK(16, 8, 4, 4) : RK(34, 28, 20, 20); len = RK(40, 48, 52, fnY == 2 ? 52 : 48); clearBullets(); swordClear(); explSmall(bo.x, bo.y, ET_CIRCLE); }
        return FALSE; }
    case 3:                                         // quatre branches qui se croisent
        if (!(f & 7)) {
            u8 s = s15, q = s15 + s14; yumAt(&qx, &qy, s, SP(48)); fireT(qx, qy, 0x10 | RAW, BG_SPREAD, q, 56, 44, 5, 2, 0, 0); yumAt(&qx, &qy, s + 0x80, SP(48)); fireT(qx, qy, 0x10 | RAW, BG_SPREAD, q + 0x80, 56, 44, 5, 2, 0, 0);
            s = -s15; q = s - s14; yumAt(&qx, &qy, s, SP(32)); fireT(qx, qy, 0x10 | RAW, BG_SPREAD, q, 56, 0, 5, 2, 0, 0); yumAt(&qx, &qy, s + 0x80, SP(32)); fireT(qx, qy, 0x10 | RAW, BG_SPREAD, q + 0x80, 56, 0, 5, 2, 0, 0);
            s15 -= 8; s14 -= 6; se(SE_KILL);
        }
        return f >= 256;
    case 4:
        if (!(f & 7)) { yumAt(&qx, &qy, s15, SP(48)); fireT(qx, qy, 0x10 | RAW, BG_SPREAD | BG_AIMED, 0, 56, 68, 5, 20, 0, 0); yumAt(&qx, &qy, 0x80 - s15, SP(48)); fireT(qx, qy, 0x10 | RAW, BG_SPREAD | BG_AIMED, 0, 56, 68, 4, 20, 0, 0); s15 += 8; se(SE_KILL); }
        return f >= 192;
    case 6:                                         // herse d'epees par les cotes, puis rafales de plus en plus rapides (s10 = vitesse)
        if (!s13) {
            if (f & 7) return FALSE;
            swordAdd(s14 ? SP(368) : SP(16), b2.y, s14, 64, 32); b2.y += SP(RK(40, 30, 24, 16)); s14 += 0x80;
            if (b2.y >= SP(376)) { b2.y = random() % SP(32); s13 = 1; }
        } else if (!(f & 3)) {
            if (s10 > 96) { s10 = 8; se(SE_BLAST); if (++s13 > 5) { s13 = 0; return FALSE; } a = aim(T106(x), T106(y)); }
            s10 += 8; fireT(x, y, 0x10 | RAW, BG_SPREAD, a, s10, 52, 5, RK(24, 16, 12, 10), 0, 0);
        }
        return FALSE;
    default:                                        // anneaux qui s'arretent et tournent a angle droit, deux fois (10 boulettes au lieu de 18 : trop lourd)
        if (!(f & 15)) {
            bool m = s15 & 1; u8 q = m ? 0x80 - s14 : s14; s16 bx = T106(x) + FX(4), by = T106(y) + FX(4);
            if (!clearT) for (u16 n = ringN(10), i = 0, w = q << 8, dw = divu(65535, n); i < n; i++, w += dw) addTurnK(bx, by, w >> 8, 38, m ? 0x40 : -0x40, DIRK(V_BLUE), (m ? 7 : 9) | FIXV);
            s14++; s15++; se(SE_KILL);
        }
        return FALSE;
    }
}
static bool yumMove(u16 f) {                        // glisse 64 images dans une direction au hasard, rebondit sur ses limites
    if (f == 1) { vel(&bo.vx, &bo.vy, rnd(), 32); bo.pat = Y_MOVE; }
    bo.x += bo.vx; bo.y += bo.vy;
    if (bo.x <= SP(48) || bo.x >= SP(336)) bo.vx = -bo.vx;
    if (bo.y <= SP(48) || bo.y >= SP(128)) bo.vy = -bo.vy;
    if (f >= 64) { bo.pat = Y_STAY; return TRUE; } return FALSE;
}
static void yumNext(bool to, s16 next) {
    phaseWon(to, 10);
    if (!to) swordClear(); nextPhase(next, bossPhase == 2 ? ET_CIRCLE : bossPhase == 5 ? ET_HORIZ : ET_NW_SE); bo.pat = Y_STAY;
}
static void yumekoUpdate(void) {
    u16 f = ++bo.f; bool to = FALSE;
    switch (bossPhase) {
    case 0:                                         // Shinki se retire par le haut, Yumeko prend sa place
        if (b2.y >= SP(-32)) { b2.y -= 16; hurtBoss(&b2, FALSE); b2.hurt = 0; }
        if (f < 64) { bossDamage(FALSE); break; }
        bo.pat = Y_MOVE; bo.x += SP(2); if (bo.x >= SP(192)) { bo.x = SP(192); bo.pat = Y_STAY; bossPhase = 1; bo.f = 0; b2.y = SP(-64); se(SE_BOMB); } break;
    case 1: bossDamage(FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; bo.mode = 1; bo.seen = 0; fnY = 0; } break;
    case 2: case 5:                                 // insaisissable pendant ses glissades
        bo.hurt = 0;
        if (!bo.mode) { if (yumMove(f)) { bo.f = 0; bo.mode = 1; to = ++bo.seen >= 20; fnY = (bossPhase == 2 ? 0 : 3) + (bo.seen & 1); } }
        else { if (yumFire(f)) { bo.f = 0; bo.mode = 0; } bossDamage(TRUE); }
        if (to || bo.hp <= bo.hpEnd) yumNext(to, bossPhase == 2 ? 5700 : 2700);
        break;
    case 3: case 6: bossDamage(TRUE); bo.pat = Y_MOVE; if (toward(&bo.x, SP(192), 4, 2) & toward(&bo.y, SP(64), 4, 1)) { bo.pat = Y_STAY; fnY = ++bossPhase == 4 ? 2 : 5; bo.f = 0; } break;
    case 4: case 7: case 8:
        yumFire(f); bossDamage(TRUE); to = f >= 2000;
        if (to || bo.hp <= bo.hpEnd) { u16 p = bossPhase; yumNext(to, p == 4 ? 4500 : p == 7 ? 1200 : 0); bo.mode = 1; fnY = p == 4 ? 3 : 6; }
        break;
    case 9: bossDamage(TRUE); bo.pat = Y_MOVE; if (toward(&bo.x, SP(192), 4, 2) & toward(&bo.y, SP(96), 4, 1)) { bo.pat = Y_STAY; bossPhase = 10; bo.f = 0; fnY = 7; } break;
    case 10: yumFire(f); bossDamage(TRUE); if (bo.hp <= 0 || f >= 1200) { swordClear(); bossEnd(); } break;
    default: swordUpdate(); bossDying(Y_STAY); return;
    }
    swordUpdate();
}
// Lasers pleins, comme lasers_render() : bord de couleur, coeur blanc, boule au depart. Un troncon de 24 pixels est dessine a l'angle exact (12 tuiles
// au plus), puis repete bout a bout en sprites ; il n'est redessine que si l'angle ou l'epaisseur change.
#define NLZ 10
#define LZ_RAM 104
#define lzPix ePix                                // tampon des textes, libre pendant un combat
static u16 lzKey[NLZ];
static void beamDraw(u32* b, u16 vram, u16 q, u8 edge, u16 k, u16 ext, u16 n) {
    u32* o = b;
    memset(b, 0, n * 96); u16 rim = ext < 3 ? 0 : ext < 7 ? 1 : 2, m = 0;
    if (q >= 32) {                                  // plutot vertical : ligne par ligne
        {
            u32 p[8][2], v = 0; for (u16 j = 0; j < ext; j++) v = v << 4 | (j < rim || j >= ext - rim ? edge : 15);
            v <<= 32 - ext * 4; for (u16 j = 0; j < 8; j++) { p[j][0] = v >> (j * 4); p[j][1] = j ? v << (32 - j * 4) : 0; }
            for (u16 y = 24; y--; b++, m += k) { u16 x = m >> 8; u32* d = b + (x >> 3) * 24; x &= 7; d[0] |= p[x][0]; if (p[x][1]) d[24] |= p[x][1]; }
        }
    } else {                                        // plutot horizontal : colonne par colonne
        u16 h = n * 8; u32 ce = (u32)edge << 28, cw = 0xF0000000;
        for (u16 x = 0; x < 24; x++, m += k) {
            if (x && !(x & 7)) { b += h; ce = (u32)edge << 28; cw = 0xF0000000; }
            u32* d = b + (m >> 8); u16 j = rim; while (j--) *d++ |= ce; j = ext - rim * 2; while (j--) *d++ |= cw; j = rim; while (j--) *d++ |= ce;
            ce >>= 4; cw >>= 4;
        }
    }
    DMA_queueDma(DMA_VRAM, o, vram * 32, n * 48, 2);
}
// Un seul quart de tour (q : 0 a 64), le reste par miroir. Trait fin et epaisseur 5 a bord bleu : images toutes pretes (beam_tiles), les autres sont dessinees
static void beamTiles(u16 i, u16 vram, u16 q, u8 w, u8 edge, u16 k, u16 ext, u16 n) {
    u16 key = 0x8000 | q << 8 | edge << 4 | w; if (lzKey[i] == key) return;
    lzKey[i] = key; if (w == 1 || (w == 5 && edge == 13)) { DMA_queueDma(DMA_VRAM, (void*)(beam_tiles + beam_off[w == 1 ? q + 65 : q] * 8), vram * 32, n * 48, 2); return; }
    beamDraw(lzPix + i * LZ_RAM, vram, q, edge, k, ext, n);
}
static struct { s16 x, y; u8 a, w, edge, n; u32 s[24]; } bCache[4];      // laser immobile : ses sprites de l'image precedente resservent (lzKey a 0 : perimes)
static void beam(u16 i, s16 bx, s16 by, u8 a, u8 w, u8 edge) {       // w : epaisseur en pixels, 1 a 5
    s16 c = sin_tab[(u8)a + 64], s = sin_tab[(u8)a]; bool same = FALSE;
    if (i < 4) {
        typeof(bCache[0])* b = &bCache[i]; same = lzKey[i] && b->a == a && b->w == w && b->edge == edge && b->x == bx && b->y == by;
        if (same && b->n && spi + b->n + (w > 2) <= 80) {
            if (w > 2) spr(bx + ((c * 9) >> 8) - 8, by + ((s * 9) >> 8) - 8, SZ(2, 2), TA(edge == 13 ? 2 : 3, T_BEAM));
            const u32* p = b->s; u32* o = (u32*)sp; u16 id = spi; for (u16 n = b->n; n--;) { *o++ = *p++ | ++id; *o++ = *p++; } sp = (VDPSprite*)o; spi = id; return;
        }
        if (!same) { b->x = bx; b->y = by; b->a = a; b->w = w; b->edge = edge; b->n = 0; }
    }
    u16 q = a & 127; bool neg = q > 64; if (neg) q = 128 - q;
    bool steep = q >= 32; u16 cq = sin_tab[q + 64], sq = sin_tab[q], big = steep ? sq : cq, k = divu((u32)(steep ? cq : sq) << 8, big), ext = divu(((u32)w << 8) + (big >> 1), big), n = (((24 * k) >> 8) + ext + 7) >> 3;
    u16 vram = T_ENEMY + (bo.kind == B_EXALICE ? 122 : bo.kind == B_MAI ? 144 : 162) + i * 12; beamTiles(i, vram, q, w, edge, k, ext, n);
    if (w > 2 && spi < 80) spr(bx + ((c * 9) >> 8) - 8, by + ((s * 9) >> 8) - 8, SZ(2, 2), TA(edge == 13 ? 2 : 3, T_BEAM));
    s16 mj = steep ? s : c, d = (mj * 9) >> 8, M, m, dM = mj < 0 ? -24 : 24, dm, sk = neg ? -(s16)k : k; if (mj < 0) d -= 24;
    M = (steep ? by : bx) + d; m = ((steep ? bx : by) << 4) + ((s16)(d * sk) >> 4) - ext * 8 - (neg ? (n * 8 - ext) << 4 : 0); dm = (24 * sk) >> 4; if (mj < 0) dm = -dm;
    u16 at = TA(2, vram) | (neg ? steep ? 0x800 : 0x1000 : 0), size = steep ? SZ(n, 3) : SZ(3, n);
    VDPSprite* o = sp; u16 left = spi < 80 ? 80 - spi : 0, id = spi;
    s16 z = m, Mz = M + 128; dM = mj < 0 ? -24 : 24;                  // ecriture directe : ces lasers comptent jusqu'a 40 sprites
    if (steep) for (; left && (u16)(Mz - 105) < 247; Mz += dM, z += dm) {
        s16 x = z >> 4; if (x <= -32 || x >= 224) { if (dm < 0 ? x <= -32 : x >= 224) break; continue; }
        o->y = Mz; ((u16*)o)[1] = (size << 8) | ++id; o->attribut = at; o->x = x + 128; o++; left--;
    } else for (; left && (u16)(Mz - 105) < 247; Mz += dM, z += dm) {
        s16 y = z >> 4; if (y <= -32 || y >= 224) { if (dm < 0 ? y <= -32 : y >= 224) break; continue; }
        o->y = y + 128; ((u16*)o)[1] = (size << 8) | ++id; o->attribut = at; o->x = Mz; o++; left--;
    }
    if (same && left && id != spi && id - spi <= 12) { const u32* p = (u32*)sp; u32* d = bCache[i].s; u16 n = bCache[i].n = id - spi; while (n--) { *d++ = *p++ & 0xFFFFFF00; *d++ = *p++; } }
    sp = o; spi = id;
}
static const u8 LZW[9] = {1, 1, 1, 2, 2, 3, 4, 4, 5};      // epaisseur PC-98 -> Megadrive
static void lasers(void) {
    if (!las.on) { if (bo.kind != B_EXALICE) memset(lzKey, 0, sizeof lzKey); return; }
    if (las.end && !--las.w) { las.on = 0; return; }
    s16 by = PX(lasFz ? lfy : bo.y); bool full = las.w >= 8, thin = bo.kind == B_SHINKI;                      // ceux de Shinki font 6 pixels au lieu de 8, d'une autre couleur
    for (u16 i = 0; i < las.n; i++) {
        s16 bx = PX((lasFz ? lfx : bo.x) + las.ox[i]), c = sin_tab[las.a[i] + 64], s = sin_tab[las.a[i]], dx = px - bx, dy = py - by;
        if (full && mul16(dx, c) + mul16(dy, s) > 0) { s32 k = mul16(dx, s) - mul16(dy, c); if (k < 4 * 256 && k > -4 * 256) touch = TRUE; }
        u8 a = las.a[i], w = LZW[las.w]; static u8 vA[8], vW[8];
        if (thin) { if (w > 4) w = 4; if (lzKey[i] && w > 1 && vW[i] > 1 && ((frame ^ i) & 3)) { a = vA[i]; w = vW[i]; } vA[i] = a; vW[i] = w; }      // un seul laser redessine par image
        beam(i, bx, by, a, w, thin ? 12 : 13);
    }
}
// Lasers projetes (Louise, Alice, Yumeko, Alice Extra) : pleins ; ils s'allongent depuis leur origine, puis s'en detachent. Angle fixe : le troncon n'est dessine qu'au depart
static u8 dTurn;
static void dartAdd(s16 x, s16 y, u8 a, u16 speed, u16 move, u8 edge) {     // x, y : unites PC-98 ; vitesse en 1/16 px PC-98 ; move : images avant de se detacher
    u16* const key = dKey; const u16 base = bo.kind == B_LOUISE ? 0 : bo.kind == B_EXALICE ? 122 : 117, N = bo.kind == B_LOUISE ? 16 : bo.kind == B_EXALICE ? 10 : 11;
    Dart *d = NULL, *e; u16 used = 0; for (e = tr; e < tr + ND; e++) if (e->on) used |= 1 << e->slot; else d = e; if (!d) return; trOn = 1;
    if (!used) memset(key, 0, sizeof key);          // la place a pu servir a autre chose
    u16 q = a & 127; bool neg = q > 64; if (neg) q = 128 - q; bool steep = q >= 32;
    u16 cq = sin_tab[q + 64], sq = sin_tab[q], big = steep ? sq : cq, k = divu((u32)(steep ? cq : sq) << 8, big), ext = divu((4 << 8) + (big >> 1), big), n = (((24 * k) >> 8) + ext + 7) >> 3, i, K = 0x8000 | edge << 8 | q;
    for (i = 0; i < N; i++) if (key[i] == K) break;
    if (i == N) {
        for (u16 j = 0; j < N; j++) { if (++dTurn >= N) dTurn = 0; if (!(used & (1 << dTurn))) break; }
        static u8 r; if (++r >= NLZ) r = 0; i = dTurn; key[i] = K; beamDraw(lzPix + r * LZ_RAM, T_ENEMY + base + i * 12, q, edge, k, ext, n);
    }
    d->on = 1; d->thin = 0; d->a = a; d->slot = i; d->edge = edge; d->neg = neg; d->steep = steep; d->n = n; d->ext = ext; d->age = 0; d->move = move; d->k = k; d->tile = T_ENEMY + base + i * 12;
    d->x = T106(x) >> 2; d->y = T106(y) >> 2; d->v = divu(speed * 7, 3); d->d0 = d->d1 = 14 * 64;
}
static void dartXY(const Dart* d, s16* x, s16* y) { s16 l = d->d0 >> 2; *x = d->x + (s16)(mul16(sin_tab[d->a + 64], l) >> 8); *y = d->y + (s16)(mul16(sin_tab[d->a], l) >> 8); }
static void dartThin(Dart* d) {                 // efface : le troncon plein laisse la place a un trait fin, trace deux fois (TH05 : deux lignes blanches qui s'ecartent)
    u16 q = d->a & 127; if (q > 64) q = 128 - q; u16 big = sin_tab[d->steep ? q : q + 64], ext = divu((1 << 8) + (big >> 1), big), n = (((24 * d->k) >> 8) + ext + 7) >> 3;
    DMA_queueDma(DMA_VRAM, (void*)(beam_tiles + beam_off[q + 65] * 8), d->tile * 32, n * 48, 2);
    for (Dart* e = tr; e < tr + ND; e++) if (e->on && e->slot == d->slot) { e->thin = 1; e->ext = ext; e->n = n; }
}
static void darts(void) {                       // une fois par image de jeu
    if (!trOn) return; trOn = 0; u16 nt = 4;
    for (Dart* d = tr; d < tr + ND; d++) if (d->on) {
        trOn = 1;
        if (clearT && d->on == 1) dartEnd(d);
        d->d1 += d->v; if (d->age >= d->move) d->d0 += d->v; else d->age++;
        if (d->on > 1) { if (++d->on > 12) { d->on = 0; continue; } if (!d->thin && nt) { nt--; dartThin(d); } }
        s16 x, y; dartXY(d, &x, &y); if ((u16)(x + 128) >= (PF + 16) * 16 || (u16)(y + 128) >= 240 * 16) { d->on = 0; continue; }
        if (d->on > 1) continue;
        s16 c = sin_tab[d->a + 64], s = sin_tab[d->a], dx = px - (x >> 4), dy = py - (y >> 4); s32 t = mul16(dx, c) + mul16(dy, s);
        if (t >= 0 && t <= (s32)((d->d1 - d->d0) >> 6) << 8) { s32 k = mul16(dx, s) - mul16(dy, c); if (k < 4 * 256 && k > -4 * 256) touch = TRUE; }
    }
}
static void drawDarts(void) {
    if (trOn) for (Dart* d = tr; d < tr + ND; d++) if (d->on && (d->on == 1 || d->thin || !(frame & 1))) {
        s16 x, y; dartXY(d, &x, &y); u8 st = d->steep, n = d->n; s16 mj = sin_tab[st ? d->a : d->a + 64], sk = d->neg ? -(s16)d->k : d->k;
        if (d->on == 1 && d->age < d->move && d->edge != 7) spr((x >> 4) - 8, (y >> 4) - 8, SZ(2, 2), TA(d->edge == 13 ? 2 : 3, T_BEAM));
        s16 L = mul16(abs(mj), (d->d1 - d->d0) >> 6) >> 8; if (L < 8) continue;
        s16 M0 = st ? y : x, m0 = (st ? x : y) - d->ext * 8 - (d->neg ? (n * 8 - d->ext) << 4 : 0); m0 -= mul16(M0 & 15, sk) >> 8; M0 >>= 4;
        u16 at = TA(2, d->tile) | (d->neg ? st ? 0x800 : 0x1000 : 0), size = st ? SZ(n, 3) : SZ(3, n);
        s16 ec = d->thin ? divu((u32)(mulu(d->on * 2 + 4, 14) / 3) << 8, abs(mj)) : 0; m0 -= ec;      // ecart de chaque trait, en 1/16 px le long du petit axe
        for (u16 t = 0; t <= d->thin; t++, m0 += ec << 1) for (s16 o = 0;; o += 24) {                 // le dernier troncon recouvre un peu le precedent
            bool last = o + 24 >= L; if (last) o = max(L - 24, 0);
            s16 j = mj < 0 ? -o - 24 : o, z = (m0 + (s16)(mul16(j, sk) >> 4)) >> 4;
            if (st) spr(z, M0 + j, size, at); else spr(M0 + j, z, size, at);
            if (last) break;
        }
    }
}
// ------------------------------------------------------------------ decor : sections du niveau
static u16 scSub, scRow, scIdx, scSpeed, scEnd, scMD; static u16 rowBuf[2][32]; static s16 scPix;
static void bgRow(u16 r) {                      // rangee r (0 = bas de l'ecran initial)
    if (r >= st0->nSec * 5) return;
    const u16* src = st0->rows + (st0->sections[r / 5] * 5 + 4 - r % 5) * 32; u16* d = rowBuf[r & 1]; memcpy(d, src, 64);      // deux rangees : la precedente attend peut-etre encore son transfert
    DMA_queueDma(DMA_VRAM, d, VR_B + (((27 - r) & 31) << 6), 32, 2);
}
static void bgInit(void) {
    scSub = scRow = scEnd = scMD = scPix = 0; scIdx = 4; scSpeed = 8;
    for (u16 r = 0; r < 29; r++) { bgRow(r); DMA_flushQueue(); }
}
static void bgScroll(void) {                    // meme rythme que l'original, tuiles a l'echelle 1/2
    scrollDelta = 0; if (scEnd) return;
    scSub += scSpeed; scrollDelta = scSpeed; 
    if (scMD < (st0->nSec * 5 - 28) * 8 * 32) { scMD += scSpeed; u16 p = scMD >> 5; if ((p >> 3) != ((u16)scPix >> 3)) bgRow(28 + (p >> 3)); scPix = p; }
    if (scSub >= SP(16)) {
        scSub -= SP(16);
        if (scRow == 0) { scRow = 4; scSpeed = st0->speeds[++scIdx]; if (!scSpeed) scEnd = 1; } else scRow--;
    }
}
#define T_ENEMY2 (T_DYN + 48)                     // Extra : images d'ennemis 28 a 39
static void enemyTiles(void) {                  // face a Alice, ses poupees et le bouclier prennent la place des ennemis
    const u32* t = st0->enemy; u16 n = st0->nEnemy;
    if (bo.kind == B_ALICE || bo.kind == B_YUMEKO || bo.kind == B_SHINKI || bo.kind == B_EXALICE) { t = st0->extra; n = st0->nExtra; } else if (bo.kind == B_DUO) { t = st0->extra; n = 162; } else if (bo.kind == B_YUKI || bo.kind == B_MAI) { t = st0->extra + 162 * 8; n = 144; }
    hard(); if (n > 252) { VDP_loadTileData(t + 252 * 8, T_ENEMY2, n - 252, DMA); n = 252; } VDP_loadTileData(t, T_ENEMY, n, DMA); VDP_loadTileData(gDot, T_GDOT, 1, CPU); VDP_loadTileData(cDot, T_CDOT, 1, CPU);
}
static u16 pal0, pal1, tone;                    // couleurs 0 et 1 hors eclair ; eclaircissement general 0-8
static bool dimmed; static u16 dim(u16 c);
static u16 palBuf2[2][64], *palBuf = palBuf2[0], starCol;                 // starCol : couleur des particules de Shinki (0 = aucune)
static void setTone(u16 k) {
    if (k == tone || toneLock) return;
    u16 L[8]; for (u16 v = 0; v < 8; v++) L[v] = v + (((7 - v) * k) >> 3);
    tone = k; palBuf = palBuf == palBuf2[0] ? palBuf2[1] : palBuf2[0];      // l'autre attend peut-etre encore son envoi
    for (u16 i = 0; i < 64; i++) {
        u16 c = !i ? pal0 : i == PULSE_SLOT && starCol ? starCol : pal_data[i], o = 0;
        if (!k) o = c; else if (k == 4) o = (c + ((~c & 0x0EEE) >> 1)) & 0x0EEE;      // cas frequents : normal, a mi-chemin du blanc
        else o = L[(c >> 1) & 7] << 1 | L[(c >> 5) & 7] << 5 | L[(c >> 9) & 7] << 9;
        palBuf[i] = o;
    }
    pal1 = palBuf[1]; DMA_queueDma(DMA_CRAM, palBuf + 2, 4, 62, 2);
}
// Niveau 2 : la porte s'ouvre en bande lumineuse (images 256-303), eclair blanc, puis etoiles filantes sur fond noir
static void palSet(u16 i, u16 c) { SYS_disableInts(); PAL_setColor(i, c); SYS_enableInts(); }     // l'interruption se sert aussi du VDP
static u16 openT; static u8 pulse, pulseDn;
#define RGBK(r, b) ((((b) * 7 + 127) / 255) << 9 | (((r) * 7 + 127) / 255) << 5 | (((r) * 7 + 127) / 255) << 1)
#define NSTAR 24
static struct { s16 x, y, vx, vy; u8 on, z; } star[NSTAR];
static void bgWipe(void) {                      // ciel noir, y compris les 3 rangees du haut : sky() les a videes, elles montreraient la couleur de fond
    hard();
    VDP_fillTileMapRect(BG_B, 1, 0, 0, 32, 28); scPix = 0; pal0 = 0; openT = 1; pulse = pulseDn = 0; memset(star, 0, sizeof star);
}
static void starSpawn(u16 i) {                  // la direction de la pluie tourne au fil du niveau
    u16 t = stageT & 4095; s16 b, x0;
    if (t < 1000) { b = 0x30; x0 = 64; } else if (t < 1128) { b = 0x30 + ((t - 1000) >> 3); x0 = 64 + ((t - 1000) >> 1); }
    else if (t < 2000) { b = 0x40; x0 = 128; } else if (t < 2128) { b = 0x40 - ((t - 2000) >> 3); x0 = 128 - ((t - 2000) >> 1); }
    else if (t < 3000) { b = 0x30; x0 = 64; } else if (t < 3128) { b = 0x30 - ((t - 3000) >> 3); x0 = 64 - ((t - 3000) >> 1); }
    else if (t < 3968) { b = 0x20; x0 = 0; } else { b = 0x20 + ((t - 3968) >> 3); x0 = (t - 3968) >> 1; }
    s16 k = random() & 31; star[i].x = T106(SP((32 - k) * 8 + x0)); star[i].y = 0; vel(&star[i].vx, &star[i].vy, b + k, 299); star[i].on = starOn = 1; star[i].z = 0;   // 8 px PC-98 par image
}
static void sky(void) {                         // niveau 2, une fois par image avant le boss
    u16 t = stageT;
    if (t < 256) return;
    if (t < 304) {
        u16 v = 303 - t; pal0 = RGBK(v, v * 5); setTone(((t - 256) * 2 * 8) / 100);
        if (!(t & 3)) {
            u16 k = (t - 256) >> 2, l = 13 - k, h = 14 + k;
            hard(); for (u16 y = 0; y < 28; y++) { VDP_setTileMapXY(BG_B, 0, l, y); VDP_setTileMapXY(BG_B, 0, h, y); if (k == 11) { VDP_setTileMapXY(BG_B, 0, l - 1, y); VDP_setTileMapXY(BG_B, 0, h + 1, y); VDP_setTileMapXY(BG_B, 0, l - 2, y); VDP_setTileMapXY(BG_B, 0, h + 2, y); } }
        }
        return;
    }
    if (!openT) bgWipe();
    if (t < 330) { u16 q = t - 304; setTone(q >= 24 ? 0 : ((96 - q * 4) * 8) / 100); return; }
    if (!(t & 3)) {
        if (!pulseDn) { if (++pulse >= 0x3F) pulseDn = 1; } else if (--pulse <= 0x20) pulseDn = 0;
        pal0 = starCol = RGBK(pulse * 2, pulse * 4); palSet(PULSE_SLOT, dimmed ? dim(pal0) : pal0);      // starCol : reste juste apres une bombe ou un eclaircissement
    }
    u16 n = NSTAR; if (openT < NSTAR * 2) { n = openT >> 1; openT++; }                       // apparition progressive
    for (u16 i = 0; i < n; i++) {
        if (!star[i].on) { starSpawn(i); continue; }
        star[i].x += star[i].vx; star[i].y += star[i].vy; if (star[i].z < 63) star[i].z++;
        if (star[i].x < FX(-8) || star[i].x > FX(PF + 8) || star[i].y > FX(228)) star[i].on = 0;
    }
}
static void drawStars(void) { if (!starOn) return; u16 k = spi >= 80; for (u16 i = 0; i < NSTAR && spi < 80; i++) if (star[i].on) { k = 1; spr((star[i].x >> 6) - 4, (star[i].y >> 6) - 4, SZ(1, 1), TA(0, T_STAR + (star[i].z >> 4))); } starOn = k; }
// ------------------------------------------------------------------ niveau 6 : Shinki. Ailes deployees, elle est dessinee par le plan B (aucun sprite)
enum { K_STILL, K_CAST, K_RIGHT, K_LEFT };
static u8 wings, bgM, wBlue, wRed, fnS, ldOn, ldFast, lined; static u16 ldT;       // ld* : lasers du diable (phase 10)
static void bgPlan(u8 k) {                          // 0 rien, 1 ailes blanches, 2 ailes violettes, 3 ville en feu
    static const struct { const u32* t; const u16* m; u16 n; } P[3] = {{plan_tiles0, plan_map0, sizeof plan_tiles0 / 32}, {plan_tiles1, plan_map1, sizeof plan_tiles1 / 32}, {plan_tiles2, plan_map2, sizeof plan_tiles2 / 32}};
    hard(); wings = k < 3 ? k : 0; scPix = 0;
    if (!k) { bbN = 0; VDP_fillTileMapRect(BG_B, 0, 0, 0, 32, 32); return; }
    bbT = P[k - 1].t; bbN = P[k - 1].n; if (pic && pic != P_DONE) { if (pic == P_BACK) picStep = 0; else if (pic == P_END) picOff(); } else VDP_loadTileData(P[k - 1].t, T_BOSSBG, P[k - 1].n, DMA); { u16 r = k == 3 ? 19 : 0; DMA_doDma(DMA_VRAM, (void*)P[k - 1].m, VR_B + r * 64, 288, 2); if (r) VDP_fillTileMapRect(BG_B, 0, 0, 0, 32, r); VDP_fillTileMapRect(BG_B, 0, 0, r + 9, 32, 23 - r); }
}
static void orbAdd(s16 x, s16 y, u8 a, u8 speed, u8 col) {      // grosses boules : 16 images pour apparaitre, indestructibles
    for (Ball* b = ball; b < ball + NBL; b++) if (!b->on) { b->on = orb3 = 3; b->fire = col; b->age = 0; b->x = x; b->y = y; vel(&b->vx, &b->vy, a, tune(speed)); return; }
}
static void orbClear(void) { for (Ball* b = ball; b < ball + NBL; b++) if (b->on == 1) { b->on = 2; b->age = 0; b->vx >>= 1; b->vy >>= 1; } }      // celles qui apparaissent finissent d'abord
static void orbUpdate(void) {
    s16 qx = mul16(px, 7022) >> 8, qy = mul16(py, 7022) >> 8; if (clearT) orbClear();
    for (Ball* b = ball; b < ball + NBL; b++) {
        if (!b->on) continue;
        if (b->on == 3) { if (++b->age >= 16) b->on = 1; continue; }
        b->x += b->vx; b->y += b->vy;
        if ((u16)(b->x + SP(16)) >= SP(416) || (u16)(b->y + SP(16)) >= SP(400)) { b->on = 0; continue; }
        if (b->on == 2) { if (++b->age >= 16) b->on = 0; continue; }
        if ((u16)(b->x - qx + SP(8)) <= SP(16) && (u16)(b->y - qy + SP(8)) <= SP(16)) touch = TRUE;
    }
}
static void cheeto(u8 a, u8 v) {                          // trainee jaune a tete chercheuse
    for (Rib* r = rib; r < rib + NR; r++) if (!r->on) {
        r->on = 1; r->a = a; r->spd = v; r->h = 0; r->col = 0; r->x = bo.x; r->y = bo.y; vel(&r->vx, &r->vy, a, v);
        for (u16 i = 0; i < 16; i++) ribPut(r, i); break;
    }
    se(SE_KILL);
}
static s16 wingX(void) { return bo.x + (s16)(random() & 4095) - SP(128); }
static s16 wingY(void) { return bo.y - (s16)(random() & 1023) + SP(16); }
static bool shFly(s16 f) { if (f < 0) return FALSE; bool e = flystep(f); bo.pat = e ? K_STILL : bo.pat == LEFTP ? K_LEFT : K_RIGHT; return e; }
static bool shFire(u16 f) {                         // phases 2 et 3, un motif ; vrai quand il est fini
    static u8 a, v; static s8 d; s16 x = bo.x, y = bo.y;
    if (f < 32) { gatherR = f >= 16; if (f == 2) { bo.pat = K_CAST; se(SE_CHARGE); } return FALSE; }
    gatherR = 0; if (f == 32) { a = rnd(); d = random() & 1 ? 2 : -2; v = 32; }
    switch (fnS) {
    case 0: if (!(f & 3)) { fireT(x, y, 0x12, BG_RING, a, v, 45, 16, 0, 0, 0); v += 8; a += d; se(SE_BLAST); } return f >= 60;
    case 1:
        if (f % RK(16, 12, 8, 4) == 0) { s16 dx, dy; vel(&dx, &dy, a, random() & 511); fireT(x + dx, y + dy, 0x12 | RAW, BG_RING, a, 32, 44, 16, 0, 0, 0); a += 8; fireT(x + dx, y + dy, 0x12 | RAW, BG_RING, a, 64, 44, 16, 0, 0, 0); se(SE_KILL); }
        return f >= 96;
    case 2: if (!(f & 1)) { fireT(x - SP(16), y, 0x12, BG_RANDOM_SPEED, 0, 28, 52, 3, 0, 0, 0); fireT(x + SP(16), y, 0x12, BG_RANDOM_SPEED, 0, 28, 116, 3, 0, 0, 0); if (f == 32) se(SE_BLAST); } return shFly((s16)f - 64);
    default: if (!(f & 3)) { fireT(x, y, 0x12 | RAW, BG_SPREAD_STACK | BG_AIMED, 0, 32, 44, 2, 4, RK(5, 6, 6, 7), RK(12, 12, 13, 13)); se(SE_BLAST); } return shFly((s16)f - 64);
    }
}
static bool wingOpen(u16 f) {                       // six rayons s'ecartent, puis les ailes se deploient
    if (f == 16) { static const u8 A[6] = {0x50, 0x48, 0x40, 0x40, 0x38, 0x30}; las.on = 1; las.end = lasFz = 0; las.n = 6; las.w = 0; memcpy(las.a, A, 6); se(SE_CHARGE); bo.pat = K_CAST; s15 = s14 = 0; }
    if (f <= 16) return FALSE;
    if (las.a[2] < 0x80) { if (stageT & 1) { for (u16 i = 0; i < 3; i++) { las.a[i]++; las.a[i + 3]--; } setTone((++s14 * 8) / 100); } return FALSE; }
    if (!s15) {
        for (u16 i = 0; i < 50; i++) fireT(wingX(), wingY(), 0x12, BG_SINGLE, 0x10 + rnd() % 0x60, 24 + (rnd() & 63), 44, 0, 0, 0, 0);
        bgPlan(1); las.w = 2; se(SE_BLAST); shk(8, 1);
    } else { if (las.w < 8) las.w++; setTone(stageT & 1 ? 4 : 0); if (s15 >= 8) { setTone(0); lasStop(); return TRUE; } }
    s15++; return FALSE;
}
static void wingRain(u16 f) {
    if (f <= 128) return;
    if (!(f & 7)) { orbAdd(random() % SP(384), SP(32) + (random() & 1023), 0x40, 48 + (rnd() & 31), 0); se(SE_KILL); }
    if (f % 24 == 0) fireT(wingX(), bo.y - (s16)(random() & 1023), 0x12, BG_SPREAD | BG_AIMED, 0, 48, 44, 5, RK(16, 12, 10, 8), 0, 0);
}
static void wingWalls(u16 f) {                      // deux murs de tirs ; les trainees cherchent le joueur entre les deux
    if (f < 128 || (f & 7)) return;
    u8 v = 48 + (rnd() & 31); fireT(bo.x, bo.y, 0x12 | RAW, BG_SPREAD, 0x68, v, 45, 6, 8, 0, 0); fireT(bo.x, bo.y, 0x12 | RAW, BG_SPREAD, 0x18, v, 45, 6, 8, 0, 0);
    if (f % RK(128, 48, 32, 24) == 0) cheeto((random() % 3) << 6, 64);
}
static void wingSym(u16 f) {
    if (f <= 128) return;
    if (f % RK(96, 32, 28, 24) == 0) orbAdd(bo.x, bo.y, aim(T106(bo.x), T106(bo.y)), 64, 1);
    if (f % 5 == 0) { u8 c = f & 127, a = c < 64 ? c * 3 : 64 - c * 3; fireT(bo.x - SP(128), bo.y, 0x12 | RAW, BG_SPREAD, a, 40, 84, 3, 2, 0, 0); fireT(bo.x + SP(128), bo.y, 0x12 | RAW, BG_SPREAD, 0x80 - a, 40, 84, 3, 2, 0, 0); se(SE_BLAST); }
}
static void wingDevil(u16 f) {                      // quatre colonnes de tirs tres rapides ; boules visees ; puis quatre lasers qui oscillent
    static u8 in, out, dir, intro, itv, li, lo, ld; static const s16 C[4] = {SP(96), SP(32), SP(-32), SP(-96)};
    if (f < 192) return;
    if (f == 192) { in = 0x20; out = 0; itv = RK(64, 40, 32, 28); intro = dir = 0; li = lo = 0x40; ld = 0; ldT = ldOn = ldFast = 0; }
    if ((bo.hp <= 5600 || f >= 1800) && !ldT) { las.on = 1; las.end = lasFz = 0; las.n = 4; las.w = 0; for (u16 i = 0; i < 4; i++) { las.a[i] = 0x40; las.ox[i] = C[i]; } lasFz = 1; lfx = bo.x; lfy = bo.y; ldT = 1; se(SE_LASER); }
    if (f % itv == 0 && intro) { s16 x = wingX(), y = wingY(); orbAdd(x, y, aim(T106(x), T106(y)), 60, 1); }
    if (!(f & 3)) {
        if (out == 0x40) intro = 1;
        u8 A[4] = {out, in, 0x80 - in, 0x80 - out}, n = intro ? 3 : 1;
        for (u16 i = 0; i < 4; i++) {
            if (intro && ((i == 1 || i == 2) ^ ((f >> 2) & 1))) continue;       // colonnes exterieures et interieures en alternance (ensemble dans l'original)
            fireT(bo.x + C[i], bo.y, 0x12 | RAW | FIXV, BG_SPREAD, A[i], 112, 84, n, 0x30, 0, 0);
            if (intro && (f & 15) == (i == 1 || i == 2 ? 4 : 0)) fireT(bo.x + C[i], bo.y, 0x10 | RAW | FIXV, BG_SPREAD, i < 2 ? 0x80 + A[i] : A[i] - 0x80, 112, 0, 3, 0x30, 0, 0);       // vers le haut, pour le decor : une salve sur quatre (toutes dans l'original)
        }
        if (!intro) { out += 4; in += 2; } else if (!dir) { out -= 2; in--; if (out == 0x30) dir = 1; } else { out += 2; in++; if (out == 0x40) dir = 0; }
        se(SE_KILL);
    }
    if (!ldT) return;
    if (ldT < 64) { ldT++; return; }
    if (ldT == 64) { ldT = 65; se(SE_LASER_ON); }
    if (las.w < 8) las.w++;
    if (!ldOn) { if (out == 0x30) ldOn = 1; }
    else if (!(f & 7)) {
        las.a[0] = lo; las.a[1] = li; las.a[2] = 0x80 - li; las.a[3] = 0x80 - lo;
        if (!ld) { lo++; li--; if (li == 0x38) ld = 1; } else { lo--; li++; if (li == 0x41) ld = 0; }
        if (!ldFast && (bo.hp <= 3800 || f >= 2500)) { ldFast = 1; itv = RK(52, 20, 16, 12); explSmall(bo.x, bo.y, ET_CIRCLE); }
    }
}
static void lastSpirals(u16 f) {
    static u8 a, red, pel; if (f < 128) return;
    if (f == 128) a = red = pel = 0;
    if (!(f & 7)) {
        s16 dx, dy; vel(&dx, &dy, a, SP(64)); orbAdd(bo.x + dx, bo.y + dy, a, 60, 0); orbAdd(bo.x - dx, bo.y - dy, a + 0x80, 60, 0); a += 8; se(SE_KILL);
        if (f >= 256 && !(f & 128)) { fireT(bo.x, bo.y, 0x12 | RAW, BG_RING, red, 32, 84, 12, 0, 0, 0); red -= 2; }
        if (f >= 512 && (f & 128)) { fireT(bo.x, bo.y, 0x12 | RAW, BG_RING, pel, 32, 0, 12, 0, 0, 0); pel += 4; }
    }
    if (f >= 720) { s16 c = ((f - 720) & 127) - 96; if (c <= 28) shFly(c); }
}
// Decor anime : particules (fusent du centre, tombent, remontent, fument) et deux lignes de points
static struct { s16 x, y, r; u8 a; } ln[2]; static s16 fall; static u8 lnN;
static void shBg(void) {
    u16 p = bossPhase; u8 m = p < 2 ? 0 : p < 4 ? 1 : p < 8 ? 2 : p < 12 ? 3 : 4;
    if (m != bgM) {
        bgM = m; if (m == 1) { bgPlan(0); pal0 = 0; wBlue = wRed = 0; } if (m == 4) { bgPlan(3); wBlue = 0; wRed = 0x60; }
        starCol = m == 4 ? 0x0008 : 0x0E00; fall = m == 2 ? 0 : fall; lnN = 0;
        for (u16 i = 0; i < 16 && m != 3; i++) { star[i].on = m != 1; starOn = 1; star[i].x = random() % FX(PF); star[i].y = random() % FX(PF); star[i].z = m == 4 ? 48 : 16 + (random() & 47); star[i].vy = m == 4 ? -40 - (s16)(random() & 127) : 0; }
        for (u16 i = 0; i < 2 && m < 3; i++) { ln[i].a = i ? 0xC0 : 0x40; ln[i].r = m == 1 ? 16 : SP(256); ln[i].x = i ? SP(320) : SP(64); ln[i].y = SP(216); }
    }
    if (!m) return;
    palSet(PULSE_SLOT, starCol);
    if (m == 1) {
        if (!(bo.f & 3)) for (u16 i = 0; i < 16; i++) if (!star[i].on) { star[i].x = star[i].y = FX(112); star[i].z = 0; star[i].on = starOn = 1; vel(&star[i].vx, &star[i].vy, rnd(), 75 + rnd() % 150); break; }
        for (u16 i = 0; i < 16; i++) if (star[i].on) { star[i].x += star[i].vx; star[i].y += star[i].vy; if (star[i].z < 62) star[i].z += 2; if ((u16)star[i].x > FX(PF) || (u16)star[i].y > FX(PF)) star[i].on = 0; }
        for (u16 i = 0; i < 2; i++) {
            s16 dx, dy; ln[i].r += SP(4); if (ln[i].r >= SP(224)) { ln[i].r = 0; lnN++; } if (p == 3) ln[i].a += lnN & 2 ? -2 : 2;
            vel(&dx, &dy, ln[i].a - 0x40, (ln[i].r >> 2) * 3); ln[i].x = SP(192) + dx; ln[i].y = SP(184) + dy;
        }
    } else if (m == 4) { for (u16 i = 0; i < 16; i++) { star[i].y += star[i].vy; if (star[i].y < FX(130)) { star[i].x = random() % FX(PF); star[i].y = FX(PF); } } }
    else {
        if (m == 2) { if (fall < 160) fall += stageT & 1; } else if (fall > -160) fall -= stageT & 1;
        s16 v = T106(fall); for (u16 i = 0; i < 16; i++) { s16 y = star[i].y + v; if (y > FX(PF)) y = 0; else if (y < 0) y = FX(PF); star[i].y = y; }
        s16 k = (stageT & 511) < 256 ? 4 : -4;                                       // les deux lignes tournent et s'ecartent de part et d'autre
        for (u16 i = 0; i < 2; i++) {
            if (ln[i].r > SP(96)) ln[i].r -= 2; ln[i].x = clamp(ln[i].x + (i ? -k : k), SP(48), SP(336)); ln[i].a += i ? -2 : 2;
            s16 g = m == 2 ? SP(80) : SP(304), d = g - ln[i].y; if (d) ln[i].y += d > 0 ? min(d, 14) : max(d, -14);
        }
    }
    if (p == 6 || p == 7) { if (wBlue < 0x80 && !(stageT & 15)) wBlue++; }
    else if (p >= 8 && p < 11) { if (wBlue) { if (!(stageT & 7)) wBlue--; } else if (p > 8 && wRed < 0x80 && !(stageT & 15)) wRed++; }
    pal0 = (((wBlue * 7 + 127) / 255) << 9) | (((wRed * 7 + 127) / 255) << 1);
}
static void drawLines(void) {
    if (bo.kind != B_SHINKI || !bgM || bgM == 4) return;
    { u16 i = frame & 1;                                                             // une ligne sur deux a chaque image
        s16 dx, dy, x = T106(ln[i].x), y = T106(ln[i].y); vel(&dx, &dy, ln[i].a, T106(ln[i].r)); x -= dx; y -= dy; dx >>= 2; dy >>= 2;
        for (u16 k = 0; k < 9 && spi < 80; k++, x += dx, y += dy) spr((x >> 6) - 4, (y >> 6) - 4, SZ(1, 1), TA(0, T_STAR));
    }
}
static void wingEdge(void) {                        // touchee : le contour des ailes change de couleur une image sur deux, comme les images d'origine
    bool h = wings && bo.hurt; if (h == lined) return;
    lined = h; palSet(EDGE1, h && wings == 1 ? EDGE1_HIT : pal_data[EDGE1]); palSet(EDGE2, h && wings == 2 ? EDGE2_HIT : pal_data[EDGE2]);
}
static void shinkiStart(void) {
    memset(&bo, 0, sizeof bo); bo.kind = B_SHINKI; bo.x = SP(192); bo.y = SP(64); bo.hp = bo.hpMax = 22800; bo.hpEnd = 20600; bossPhase = 0; las.on = 0; memset(las.ox, 0, sizeof las.ox);
    memset(rib, 0, sizeof rib); memset(ball, 0, sizeof ball); memset(star, 0, sizeof star);
}
static void shNext(bool to, s16 next) {
    phaseWon(to, bossPhase < 4 ? 10 : 25);
    lasStop(); if (!to) orbClear(); if (bossPhase == 10) shk(16, 1); nextPhase(next, bossPhase < 4 ? ET_NW_SE : bossPhase == 6 || bossPhase == 9 ? ET_SW_NE : ET_HORIZ);
}
static void shinkiUpdate(void) {
    u16 f = ++bo.f; bool to = FALSE; static const u8 RX[4] = {29, 20, 26, 29};      // ailes : cible plus large, selon le personnage
    switch (bossPhase) {
    case 0: bossDamage(FALSE); if (f >= 192) { bossPhase = 1; bo.f = 0; gatherR = 0; se(SE_BOMB); } break;
    case 1: bossDamage(FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; bo.mode = 1; fnS = 0; } break;
    case 2: case 3:
        if (bo.mode) { if (shFire(f)) { bo.f = 0; bo.mode = 0; bo.pat = K_STILL; } }
        else if (shFly((s16)f - 32)) { bo.f = 0; bo.mode = 1; to = ++bo.seen >= 16; fnS = (bossPhase - 2) * 2 + (bo.seen & 1); }
        bossDamage(TRUE); if (to || bo.hp <= bo.hpEnd) { shNext(to, bossPhase == 2 ? 18400 : 14600); bo.mode = 1; fnS = 2; }
        break;
    case 4: bossDamage(TRUE); bo.pat = bo.x > SP(192) ? K_LEFT : K_RIGHT; if (toward(&bo.x, SP(192), 4, 2) & toward(&bo.y, SP(80), 4, 1)) { bo.pat = K_STILL; bossPhase = 5; bo.f = 0; } break;
    case 5: bossDamage(TRUE); if (wingOpen(f)) { bossPhase = 6; bo.f = 0; bo.vy = 0; bo.side = 0; hitRx = RX[chr]; } break;
    case 6: case 7: case 9: case 10: {
        if (!(stageT & 3)) { if (!bo.side) { if (++bo.vy >= 16) bo.side = 1; } else if (--bo.vy <= -16) bo.side = 0; bo.y += bo.vy; }
        if (bossPhase == 6) wingRain(f); else if (bossPhase == 7) wingWalls(f); else if (bossPhase == 9) wingSym(f); else wingDevil(f);
        s16 h = bo.hp; bossDamage(TRUE); bool nob = bossPhase > 8 && bombT; if (nob) bo.hp = h - 1;                   // un point par image pendant une bombe, sans pouvoir finir la phase
        to = f >= 3000; if (to || (bo.hp <= bo.hpEnd && !nob)) shNext(to, bossPhase == 6 ? 11600 : bossPhase == 7 ? 8600 : bossPhase == 9 ? 2800 : 0);
        break; }
    case 8:
        bossDamage(TRUE); if (f == 128) se(SE_CHARGE); if (f >= 160 && f < 192) bo.y += f & 1 ? SP(2) : SP(-2);
        if (f == 192) { for (u16 i = 0; i < 16; i++) orbAdd(wingX(), wingY(), 0x20 + (rnd() & 63), 32 + (rnd() & 63), 1); bgPlan(2); se(SE_BLAST); shk(8, 1); }
        if (f >= 200) { bossPhase = 9; bo.f = 0; } break;
    case 11: bossDamage(TRUE); setTone(f & 1 ? 0 : 4); if (f > 16) { setTone(0); bossPhase = 12; bo.pat = K_STILL; hitRx = 0; se(SE_BOMB); memset(las.ox, 0, sizeof las.ox); } break;
    case 12: lastSpirals(f); bossDamage(TRUE); if (bo.hp <= 0 || f >= 3000) { orbClear(); memset(rib, 0, sizeof rib); bossEnd(); } break;
    default: bossDying(K_STILL);
    }
    orbUpdate(); ribUpdate(); shBg(); if (wings) scPix = PX(bo.y) - 40; wingEdge();
}
#include "entree.h"
#include "extra.h"
static void bgStage(void) {                    // comme l'original : le decor du niveau revient a la grande explosion du boss
    if (stageN == 5) return;
    picOff(); hard(); { u16 v = vtimer; while (vtimer == v); } if (stageN == 1) VDP_fillTileMapRect(BG_B, 1, 0, 0, 32, 32); u16 p = scMD >> 5; for (u16 r = p >> 3; r < (p >> 3) + 29; r++) { bgRow(r); DMA_flushQueue(); }
    VDP_fillTileMapRect(BG_B, 1, 28, 0, 4, 32);      // colonnes hors champ en noir : la secousse les decouvre
    scPix = p; if (stageN != 1) pal0 = st0->pal0; hexOn = 0; bbN = 0; fw[0].on = fw[1].on = 0; if (stageN != 1) DMA_queueDma(DMA_CRAM, (void*)(pal_data + 2), 4, 14, 2);
}
static void loadStage(u16 n) {                  // tuiles, decor et palette d'un niveau
    bbN = 0; pic = toneLock = 0; pubB = VR_B; stageN = n; st0 = &stages[n]; hard(); VDP_loadTileData(st0->bg, T_STAGE, st0->nBg, DMA); enemyTiles();
    fxLoad(); DMA_flushQueue(); memset(spl, 0, sizeof spl); splN = 0;
    PAL_setColors(0, pal_data, 64, CPU); pal0 = st0->pal0; pal1 = pal_data[1]; tone = 0; openT = bbOn = 0; starCol = 0; wings = bgM = lined = hexOn = 0; hitRx = 0; memset(star, 0, sizeof star); bgInit();
}

// ------------------------------------------------------------------ joueur
static void resetPlayer(void) { px = 112; py = 187; inv = 64; }
static bool ex6; static u8 optLives, optBombs; u16 optRank = R_NORMAL;
static u16 recRank(void) { return startStage == EXTRA ? 4 : optRank; }          // rang de la partie : 4 = Extra
static const char* const rankName[5] = {"  EASY  ", " NORMAL ", "  HARD  ", "LUNATIC ", "  EXTRA "};
#define LIVES0 (ex6 ? 2 : optLives - 1)         // reglables dans les options, sauf pour l'Extra
#define BOMBS0 (ex6 ? 3 : optBombs)
static void respawn(void) { px = 112; py = 214; lockT = 32; clearT = 32; }      // revient par le bas, commandes bloquees
// Le milieu du corps (sans ruban ni pointe de chapeau) tombe sur le point de collision, pose par pose : droit, gauche, droite
static const s8 plDx[12] = {-1, 1, -1, 0, 0, -2, 0, 0, 0, 0, 1, -2}, plDy[4] = {0, 1, -2, -1};
static void playerSpr(u16 pal) { spr(px - 12 + plDx[chr * 3 + moveCel], py - 16 + plDy[chr], SZ(3, 4), TA(pal, T_DYN)); }
static void hitPlayer(void) { missT = 40; lockT = 72; inv = 192; }              // 8 images pour se sauver avec une bombe
static void die(void) {                         // la mort elle-meme, 8 images apres le contact
    u16 l = power >> 2; overflow = 0; missDrops(); power -= min(l, 16); se(SE_MISS); res.miss++; if (playperf > 38) playperf = 38; perf(-4);
}
// Jauge de reve pendant la mort et les bombes : elle se vide deux fois plus vite hors du combat contre le boss (regle de TH05)
#define BOSSFIGHT (BIGBOSS(bo.kind) && bossPhase)
static void missUpdate(void) {
    if (!missT) return;
    if (--missT == 32) die();
    if (missT < 4 && lives) setTone(missT & 1 ? 4 : 0);
    if (missT <= 32 && (!BOSSFIGHT || (missT & 1))) dream = dream > 2 ? dream - 2 : 1;
    if (missT) return;
    if (!lives && !over) { over = 1; scrollDelta = 0; nShots = 0; return; }
    if (lives && !over) lives--;
    bombs = BOMBS0; respawn();
}
#include "shots.h"
static void addShot(const Vol* v) {
    if (nShots >= NS) return;
    Shot* s = &shots[nShots++]; s->age = 0; s->x = FX(px + 4) + v->dx; s->y = FX(py + 4); s->dmg = v->dmg; s->type = v->type & 7; s->attr = TA(1, T_SHOT) + (v->type & 8); s->ang = v->ang; s->vx = v->vx; s->vy = v->vy;
    if (v->rng) { s->ang += (random() >> 3) & (v->rng - 1); s->vx = mul16(sin_tab[s->ang + 64], 448) >> 8; s->vy = mul16(sin_tab[s->ang], 448) >> 8; }
}
static u16 shotLevel(void) { static const u8 P[9] = {6, 12, 16, 24, 32, 48, 72, 96, 128}; u16 l = 0; while (l < 9 && power >= P[l]) l++; return l; }
static void fireShots(void) {                   // cycle de 18 images, qui va toujours jusqu'au bout, comme dans TH05
    if (lockT) return; if (!shotPhase) { if (!(joy & BTN_SHOT)) return; shotPhase = 18; }
    if (chr == MARISA && bombT) return;          // pas de tir pendant son rayon
    u16 t = 18 - shotPhase--; if (t % 3) return;
    u8 w = 4 | (t % 6 ? 0 : 1) | (t % 9 ? 0 : 2) | (t ? 0 : 8);
    if (w & 1) se(SE_SHOT);
    for (const Vol* v = volley[chr][shotLevel()]; v->when; v++) if (v->when & w) addShot(v);
}
static void moveShots(void) {
    s16 tx = 0, ty = 0; bool tg = FALSE;         // cible : boss, sinon l'ennemi le plus bas (regle de TH05)
    if (chr == REIMU) {
        if (bo.kind && !bo.dying) { const Boss* b = bo.kind == B_DUO && b2.y >= bo.y ? &b2 : &bo; tg = TRUE; tx = T106(b->x) + FX(4); ty = T106(b->y) + FX(4); }
        else { s16 by = 0; Enemy* t = NULL; for (Enemy* e = en; e < en + enHi; e++) if (e->on && e->damageable && e->hp != -1 && e->y > by && e->y < SP(368)) { by = e->y; t = e; } if (t) { tg = TRUE; tx = T106(t->x) + FX(4); ty = T106(t->y) + FX(4); } }
    }
    if (chr <= MARISA) for (Shot* s = shots, *e = shots + nShots; s < e; s++) {
        u8 k = s->type; if (!k) continue;
        if (k == 1) {                            // corrige un quart de l'ecart par image, pendant 16 images seulement
            if (s->age >= 16) s->type = 0;
            else if (tg && (s->age & 1)) {       // une image sur deux, avec le double de correction
                u8 a = angleTo(tx - (s16)s->x, ty - (s16)s->y); s8 d = a - s->ang;
                if (d > -16 && d < 16) s->ang = a; else s->ang += d * 7 / 16;
                s->vx = mul16(sin_tab[s->ang + 64], 448) >> 8; s->vy = mul16(sin_tab[s->ang], 448) >> 8;
            }
        } else { s->vy -= 9; if (k == 2) s->vx += 2; else if (k == 3) s->vx -= 2; }
    }
    shotHalf = nShots > 26;                      // beaucoup de tirs : une moitie par image, deplacee de deux pas et seule dessinee
    if (shotHalf) shots_half(shots, row, &nShots, frame & 1); else shots_move(shots, row, &nShots);
}
static void startBomb(void) {
    const Chara* c = &charas[chr]; missT = lockT = 0;
    bombs--; res.bombs++; bombT = c->bombT; inv = c->bombInv; if (pic) picOff(); pic = 0; flash = 0; wipe(100); clearT = c->bombClear; pull = 1; perf(-1); se(SE_BOMB);
}
static s16 podX, podY;                          // options : un pas derriere le joueur (sa position moins sa vitesse, meme contre un bord)
static void player(void) {
    s16 mx = 0, my = 0;
    bool slow = (joy & BTN_SLOW) != 0; static u16 fr; static const u8 DG[4] = {23, 28, 30, 23};      // en diagonale, chaque axe va moins vite
    u16 q = (joy & (BUTTON_LEFT | BUTTON_RIGHT)) && (joy & (BUTTON_UP | BUTTON_DOWN)) ? DG[chr] : charas[chr].speed; q = (slow ? q >> 1 : q) + fr; s16 v = q >> 4; fr = q & 15;
    moveCel = 0;
    if (lockT) { lockT--; if (!missT) { my = -py; py = 177 + lockT * 7 / 6; my += py; } }
    else {
    if (joy & BUTTON_LEFT) { px -= v; mx = -v; moveCel = 1; }
    if (joy & BUTTON_RIGHT) { px += v; mx += v; moveCel = 2; }
    if (joy & BUTTON_UP) { py -= v; my = -v; }
    if (joy & BUTTON_DOWN) { py += v; my += v; }
    px = clamp(px, 5, 219); py = clamp(py, 5, 205);
    }
    podX = px - mx; podY = py - my;
    fireShots();
    if ((joy & ~joyOld & BTN_BOMB) && bombs && !bombT && !over && (!missT || missT > 32)) startBomb();
    missUpdate(); if (over == 1) return;
    if (bombT) {                                // bruitages des bombes, proportionnes a leur duree ici
        u16 el = charas[chr].bombT - bombT, end = charas[chr].bombPull;
        if (!(el & 3) && el < end && (chr == YUUKA || (chr == REIMU && el >= 60))) se(SE_PULSE);
        if (el == end || (chr == MARISA && el < end && el >= 16 && !(el & 3))) se(SE_BLAST);
        if (el == end) pull = 0;
        bombT--; if (!(el & 1) && ((el & 2) || !BOSSFIGHT) && el < end && dream > 1 && (el >= 32 || chr == MARISA || chr == MIMA)) dream--; }
    if (clearT) { clearT--; if (NBUL) { PTS(mulu(NBUL, 100)); decStart(); ctx.count = 0; ny = 0; fogClear(); } }      // chaque boulette effacee vaut 1000
    if (inv) inv--;
    moveShots(); itemsUpdate();
}
// ------------------------------------------------------------------ affichage
static u16 curPl;
#define T_BOSS2 (T_ENEMY + 208)                   // seconde soeur, a la suite des rubans
static void dynTiles(void) {                    // images chargees a la volee : joueur 12 tuiles, boss 36
    u16 k = chr * 3 + moveCel; if (k != curPl) { curPl = k; DMA_queueDma(DMA_VRAM, (void*)(player_tiles + k * 96), T_DYN * 32, 192, 2); }
    if (blast && !(bo.kind == B_DUO && loser)) { if (curSara != 0x100 + blast) { curSara = 0x100 + blast; blastTiles(T_DYN + 12); } }
    else if (bo.kind == B_MID) { if (bossPhase) { u16 c = ((frame >> 1) & 3) + (bossPhase == 1 ? 4 : 0); if (c != curSara) { curSara = c; DMA_queueDma(DMA_VRAM, (void*)(c > 3 ? ePix + (c - 4) * 200 : rond_tiles + c * 200), (T_DYN + 12) * 32, 400, 2); } } }
    else if (bo.kind >= B_SARA) {
        u16 c = bo.pat; const u32* src = MIDBIG(bo.kind) ? st0->midSpr : st0->bossSpr;
        if (bo.kind == B_MID2) c += c ? (frame >> 1) & 3 : (frame >> 2) & 3; else if (bo.kind == B_LOUISE) c += (frame >> 2) & 3;
        else if (bo.kind == B_MID3) { if (!c) c = (frame >> 3) & 1; }
        else if (bo.kind == B_MID4) c += (frame >> 2) & 3;
        else if (bo.kind == B_MID5 || bo.kind == B_SHINKI || bo.kind == B_MID6) ; else if (bo.kind == B_EXALICE) { if (ghost & 1) c += 8; } else if (bo.kind == B_YUMEKO) c += (frame >> 2) & 3;
        else if (bo.kind >= B_DUO) { if ((c & 7) == D_SHOOT) c += (frame >> 1) & 3; if (bo.kind == B_YUKI) c += 16; }
        else if (bo.kind == B_ALICE) c += c == A_STAY ? (frame >> 2) & 3 : c == A_GATHER ? (frame >> 1) & 1 : (frame >> 2) & 1;
        else if (c == STAY) c += (frame >> 2) & 3; else if (c == RIGHTP || c == LEFTP) c += (frame >> 2) & 1;
        if (c != curSara) { curSara = c; DMA_queueDma(DMA_VRAM, (void*)(src + c * 288), (T_DYN + 12) * 32, 576, 2); }
    }
    if (bo.kind == B_YUMEKO && !bossPhase && curB2 != Y_SHINKI) { curB2 = Y_SHINKI; DMA_queueDma(DMA_VRAM, (void*)(st0->bossSpr + Y_SHINKI * 288), T_BOSS2 * 32, 576, 2); }
    if (bo.kind == B_DUO) { u16 c = 16 + b2.pat; if (b2.pat == D_SHOOT) c += (frame >> 1) & 3; if (blast && loser) { if (curB2 != 0x100 + blast) { curB2 = 0x100 + blast; blastTiles(T_BOSS2); } } else if (c != curB2) { curB2 = c; DMA_queueDma(DMA_VRAM, (void*)(st0->bossSpr + c * 288), T_BOSS2 * 32, 576, 2); } }
}
static void drawBoss(const Boss* b, u16 t) {
    s16 x = PX(b->x), y = PX(b->y) - 4; t |= SILH(b->hurt);
    spr(x - 24, y - 24, SZ(3, 3), t); spr(x, y - 24, SZ(3, 3), t + 9); spr(x - 24, y, SZ(3, 3), t + 18); spr(x, y, SZ(3, 3), t + 27);
}
static void drawBig(void) {                     // boss et mini-boss de 48x48
    if (blast || !(bo.kind == B_SHINKI && wings && pic != P_SHOW)) drawBoss(&bo, TA(2, T_DYN + 12));
    if (bo.kind == B_DUO || (bo.kind == B_YUMEKO && !bossPhase)) drawBoss(&b2, TA(2, T_BOSS2));
}
static __attribute__((noinline)) void drawEnemies(void) {      // a part : dans draw(), GCC ralentissait le reste
    const u16 tE = TA(2, T_ENEMY), tE2 = stageN == EXTRA ? TA(2, T_ENEMY2 - 252) : tE; VDPSprite* o = sp; u16 k = spi;
    for (Enemy *e = en, *const eE = en + enHi; e < eE; e++) if (e->on && e->pat >= 180) {
        if (e->cels > 1 && ++e->celF >= e->cframes) { e->celF = 0; if (++e->cel >= e->cels) e->cel = 0; }
        s16 x = e->mx, y = e->my; if (k >= 80 || (u16)(y + 35) >= 271 || (u16)(x + 19) >= 263) continue;      // memes limites que spr()
        u16 c = e->pat + e->cel - 180; k++; o->y = y + 116; ((u16*)o)[1] = (SZ(3, 3) << 8) | k; o->attribut = ((c >= 28 ? tE2 : tE) + (c << 3) + c) | SILH(e->on & 0x80); e->on = 1; o->x = x + 116; o++;
    }
    sp = o; spi = k;
}
static void draw(void) {
    bool dead = missT && missT <= 32;
    if (dead && missT > 1) for (u16 i = 0, n = 33 - missT, r = n * 49 / 12; i < 8; i++) { s16 gx, gy; u8 a = n * 8 + (i << 6); if (i == 4) r >>= 1; vel(&gx, &gy, i < 4 ? a : (i << 6) - n * 8, r); spr(px + gx - 16, py + gy - 16, SZ(4, 4), TA(1, T_RING)); }      // quatre grands anneaux, quatre autres a mi-rayon en sens inverse
    if (over != 1 && !dead) playerSpr(inv && !(frame & 3) && over != 3 ? 3 : 1);      // pendant le bonus, la palette 3 porte les couleurs du texte
    if (power >= 12 && over != 1 && !dead) { u16 t = TA(1, T_POD); spr(podX - 14 - 8, podY - 8, SZ(2, 2), t); spr(podX + 14 - 8, podY - 8, SZ(2, 2), t); }
    while (bmHi && !booms[bmHi - 1].on) bmHi--;
    for (Boom* b = booms; b < booms + bmHi; b++) if (b->on) { u16 c = b->t >> 2; if (c < 4 || fxOk) spr(b->x - 12, b->y - 12, SZ(3, 3), TA(2, c < 4 ? T_KILL + c * 9 : T_KILL2 - 36 + c * 9)); if (++b->t >= 32) b->on = 0; }
    if (bo.kind == B_SARA && bossPhase < 2) saraRings();
    fogDraw(); gatherDraw(); hitsDraw(); lasers(); drawPups(); drawDuo(); drawSwords(); drawAlice();
    if (bo.kind >= B_SARA) drawBig();
    else if (bo.kind == B_MID) {
        s16 x = PX(bo.x), y = PX(bo.y); spr(x - 12, y - 12, SZ(3, 3), TA(2, T_ENEMY + (bo.pat + ((frame >> 2) & 3)) * 9));
        if (bossPhase) { u16 t = TA(2, T_DYN + 12) | SILH(bo.hurt); spr(x - 20, y - 20, SZ(4, 4), t); spr(x + 12, y - 20, SZ(1, 4), t + 16); spr(x - 20, y + 12, SZ(4, 1), t + 20); spr(x + 12, y + 12, SZ(1, 1), t + 24); }      // cercle magique ; lui seul blanchit
    }
    if (enHi) drawEnemies();
    if (shotHalf) { u16 h = frame & 1; spi = shots_draw(shots + h, (nShots + 1 - h) >> 1, sp, spi, 40); }
    else spi = shots_draw(shots, nShots, sp, spi, 20);
    sp = spBuf + spi;
    drawDarts();
    for (Item *i = items, *const iE = items + itHi; i < iE; i++) if (i->on) spr(PX(i->x) - 8, PX(i->y) - 8, SZ(2, 2), TA(1, T_ITEM + i->type * 4));
    splashDraw();
}
static bool dotOff;                            // ecran en train de s'eteindre
static void hitboxSprite(void) {                // point permanent, anneau pulse si une boulette approche
    static u16 alert; VDPSprite* s = spBuf;
    if (ctx.near) alert = 10; else if (alert) alert--;
    u16 f = alert ? 1 + ((frame >> 2) & 1) : 0;
    s->y = over == 1 || missT || dotOff ? 0 : py - 8 + 128; ((u16*)s)[1] = (SZ(2, 2) << 8) | 1;
    s->attribut = 0x8000 | TA(1, T_HITBOX + f * 4); s->x = px - 8 + 128;
}
// Panneau de droite : lettrage et symboles d'origine (gen/hud.py), palette 1. Barres de 56 ou 80 pixels, cinq symboles de 11 pixels, chiffres de 8x16.
#include "hud_data.h"
#define T_ICONS (T_UI + 110)                    // 2 x 14 tuiles : vies, bombes
#define T_BARS  2008                            // 7 + 7 + 10 tuiles : reve, puissance, ennemi ; 1998-2007 = croix et etoiles (T_FIX de gen/th05.py)
#define T_DIGIT (TILE_FONT_INDEX + 62)          // 20 tuiles
#define T_RANK  (TILE_FONT_INDEX + 82)          // 14 tuiles, a la suite du lettrage
#define HW(t)   (0xA000 | (t))
static u32 barBuf[24 * 8], icoBuf[2][14 * 8];
static void bar(u16 k, u16 v, u16 max, u16 col) {
    static const u8 C[7][2] = {{14, 13}, {3, 2}, {7, 6}, {5, 4}, {15, 7}, {9, 8}, {15, 10}};     // rouge, magenta, bleu, vert, cyan, jaune, blanc : clair et fonce
    u16 w = k == 2 ? 80 : 56, n = v >= max ? w : divu(mulu(v, w) + max - 1, max); u32 hi = C[col][0] * 0x11111111UL, lo = C[col][1] * 0x11111111UL; u32 *d0 = barBuf + k * 56, *d = d0;
    bool full = k < 2 && v >= max; const u32* x = hud_max;
    for (u16 i = 0; i < w >> 3; i++, n = n > 8 ? n - 8 : 0) {
        if (full && i) { for (u16 y = 0; y < 8; y++, x++) *d++ = (*x & (y < 5 ? hi : lo)) | (0x11111111 & ~*x); continue; }      // "MAX" en creux
        u32 m = n >= 8 ? 0xFFFFFFFF : n ? ~(0xFFFFFFFFUL >> (n * 4)) : 0, bk = 0x11111111 & ~m, h = (hi & m) | bk, l = (lo & m) | bk;
        *d++ = 0x22222222; *d++ = h; *d++ = h; *d++ = h; *d++ = h; *d++ = l; *d++ = l; *d++ = 0x22222222;
    }
    DMA_queueDma(DMA_VRAM, d0, (T_BARS + k * 7) * 32, w << 1, 2);
}
static void put16(u16 t, u16 x, u16 y) { VDP_setTileMapXY(WINDOW, t, x, y); VDP_setTileMapXY(WINDOW, t == HW(1) ? t : t + 1, x, y + 1); }
static void digits(u32 v, u16 n, u16 x, u16 y, bool zero) {      // n chiffres ; zero : garder les zeros de tete
    char s[12]; uintToStr(v, s, n); u16 i = 0; if (!zero) for (; i < n - 1 && s[i] == '0'; i++) put16(HW(1), x + i, y);
    for (; i < n; i++) put16(HW(T_DIGIT + ((s[i] - '0') << 1)), x + i, y);
}
static void icons(u16 k, u16 n, u16 y) {        // cinq symboles au plus, un nombre au-dela
    u32* d = icoBuf[k]; const u32* s = hud_icons + k * 112; u16 e = (n > 5 ? 1 : n) * 11;
    for (u16 r = 0; r < 2; r++) for (u16 i = 0, w = e; i < 7; i++, w = w > 8 ? w - 8 : 0) { u32 m = w >= 8 ? 0xFFFFFFFF : w ? ~(0xFFFFFFFFUL >> (w * 4)) : 0; for (u16 l = 0; l < 8; l++) *d++ = (*s++ & m) | (0x11111111 & ~m); }
    DMA_queueDma(DMA_VRAM, icoBuf[k], (T_ICONS + k * 14) * 32, 224, 2);
    for (u16 i = 0; i < 14; i++) VDP_setTileMapXY(WINDOW, HW(T_ICONS + k * 14 + i), 33 + i % 7, y + i / 7);
    if (n > 5) digits(n, 2, 36, y, FALSE);
}
static u32 hudOld[16];                          // un compteur n'est redessine que s'il a change
static bool hudNew(u16 i, u32 v) { if (hudOld[i] == v) return FALSE; hudOld[i] = v; return TRUE; }
static u32 shS, shB, shOld; static u16 shD;     // score affiche (binaire, puis decimal code), dernier trace ; shD : pas par image
static u32 toBcd(u32 v) { char s[12]; uintToStr(v, s, 8); u32 b = 0; for (const char* p = s; *p; p++) b = b << 4 | (*p - '0'); return b; }
static void scoreRoll(void) {                   // TH05 : un trente-deuxieme du reste par image, sans jamais ralentir avant la fin ; 10 au moins, 61110 au plus
    static u32 step; if (score == shS && shB == shOld && hudOld[0] == 0) return;
    if (score < shS || hudOld[0]) { shS = score; shB = toBcd(score); shD = 0; }
    else if (score != shS) {
        u32 d = score - shS, t = d >> 5; u16 n = t < 10 ? 10 : t > 61110 ? 61110 : divu(t, 10) * 10, o = shD; if (shD > d) shD = d; if (shD < n) shD = n; if (shD > d) shD = d;
        if (shD != o) { u16 q = divu(shD, 10), a = divu(q, 1000), b, c; q -= mulu(a, 1000); b = divu(q, 100); q -= b * 100; c = divu(q, 10); step = (u32)(a << 12 | b << 8 | c << 4 | (q - c * 10)) << 4; }      // multiple de 10, quatre chiffres
        shS += shD; u32 *a = &shB + 1, *b = &step + 1; __asm__ volatile("move.w #4,%%ccr\n\tabcd -(%1),-(%0)\n\tabcd -(%1),-(%0)\n\tabcd -(%1),-(%0)\n\tabcd -(%1),-(%0)" : "+a"(a), "+a"(b) : : "cc", "memory");
    }
    u32 v = shB, x = hudOld[0] ? 0xFFFFFFFF : v ^ shOld; shOld = v; hudOld[0] = 0;
    const u16 w = VDP_getWindowAddress(); VDP_setAutoInc(128);       // un chiffre : deux cases l'une sous l'autre
    for (u16 a = w + ((6 << 6) + 38) * 2; x; a -= 2, x >>= 4, v >>= 4) if (x & 15) { const u16 t = HW(T_DIGIT + (((u16)v & 15) << 1)); *(vu32*)VDP_CTRL_PORT = VDP_WRITE_VRAM_ADDR((u32)a); *(vu16*)VDP_DATA_PORT = t; *(vu16*)VDP_DATA_PORT = t == HW(1) ? t : t + 1; }
    VDP_setAutoInc(2);
}
#include "record.h"
static void hud(void) {                         // une ligne par image au plus : cout constant
    u16 v; scoreRoll();
    switch (frame & 15) {
    case 12: { u32 t = max(hiTop, shS); if (hudNew(8, t)) digits(t, 8, 31, 2, TRUE); break; }
    case 1: { static u16 cur; u16 m = bo.kind && bo.hpMax ? bo.hpMax : 1; v = bo.kind && bo.hp > 0 ? bo.hp : 0; if (bo.kind == B_DUO && b2.hp > 0) v += b2.hp;      // se remplit peu a peu, comme l'original
        v = v >= m ? 80 : v ? divu(mulu(v, 80), m) + 1 : 0; cur = cur + 8 < v ? cur + 8 : v; static const u8 H[5] = {0, 1, 4, 5, 6}; if (hudNew(1, cur)) bar(2, cur, 80, H[cur / 20]);
        if (hudNew(10, cur != 0)) for (u16 i = 0; i < 12; i++) VDP_setTileMapXY(WINDOW, cur ? hud_enemy[i] : HW(1), 32 + i % 6, 8 + i / 6);      // legende et barre seulement face a un boss
        if (hudNew(11, cur != 0)) for (u16 i = 0; i < 10; i++) VDP_setTileMapXY(WINDOW, HW(cur ? T_BARS + 14 + i : 1), 29 + i, 10); break; }
    case 2: if (hudNew(2, lives)) icons(0, lives, 13); break;    case 3: if (hudNew(3, bombs)) icons(1, bombs, 11); break;
    case 4: if (hudNew(4, points)) digits(points, 5, 34, 15, FALSE); break; case 5: if (hudNew(5, graze - graze0)) digits(graze - graze0, 5, 34, 19, FALSE); break;
    case 6: if (hudNew(6, dream)) { static const u8 D[9] = {0, 0, 1, 1, 2, 3, 4, 5, 6}; bar(0, dream, DREAM_MAX, D[dream >> 4]); } break;
    case 7: if (hudNew(7, power)) { static const u8 P[10] = {0, 0, 0, 1, 1, 2, 3, 4, 5, 6}; bar(1, power, POWER_MAX, P[shotLevel()]); } break;
    case 9: if (hudNew(9, points - points0)) digits(points - points0, 5, 34, 17, FALSE); break;
    }
}
static u8 demoN;                                // demo en cours, 0 = vraie partie
#include "overlay.h"
// Dialogues : page du niveau en cours dans la langue choisie
static const Page* dlgPage(u16 k) { return lang ? lang_dlg[lang - 1][stageN][k] : st0->dialogs[k]; }
static void textC(const char* s, u16 y) { text(s, (28 - tlen(s)) >> 1, y); }
static void popDraw(void) {                     // le message glisse depuis la droite jusqu'au centre et reste 128 images en tout
    if (!popF) return;
    char b[30]; memcpy(b, popS, popN + 1); if (popV) { b[popN] = ' '; uintToStr(popV, b + popN + 1, 1); }
    s16 n = strlen(b), x = 28 - popF, d = (28 - n) >> 1;
    if (x < d) x = d; if (n > 28 - x) b[28 - x] = 0; text(b, x, 1); if (++popF > 128) popF = 0;
}
static void textN(const char* a, u16 n, const char* b, u16 x, u16 y) { char s[32]; strcpy(s, a); u16 l = strlen(s); if (s[l - 1] != ' ') s[l++] = ' '; s[l] = '1' + n; strcpy(s + l + 1, b); text(s, x, y); }
static u16 pub0, pub1, pubS;                    // couleurs 0 et 1, defilement de l'image a montrer
static void flush(bool play) {
    sp = NULL; u16 n = spi;
    if (!n) { spBuf[0].y = 0; ((u16*)spBuf)[1] = 0; n = 1; } else ((u16*)&spBuf[n - 1])[1] &= 0xFF00;
    DMA_queueDma(DMA_VRAM, spBuf, VDP_SPRITE_TABLE, n * 4, 2);
    DMA_queueDma(DMA_VRAM, MAPROW0 + 32, VR_A, 28 * 32, 2);
    u16 c0 = flash ? 0x0AAA : tone ? palBuf[0] : pal0, c1 = flash > 2 ? 0x0444 : pal1; if (flash) flash--; if (dimmed) { c0 = dim(c0); c1 = 0; }
    if (play) { pub0 = c0; pub1 = c1; pubS = (pic == P_SHOW ? 0 : -scPix) + (shake ? (shake & 2 ? shakeA : -shakeA) : 0); if (shake) { shake--; static u16 hs[2]; hs[0] = hs[1] = !shake ? 0 : shake & 1 ? shakeA : -shakeA; DMA_queueDma(DMA_VRAM, hs, 0xC800, 2, 2); } return; }
    VDP_setVerticalScrollVSync(BG_B, -scPix); PAL_setColor(0, c0); PAL_setColor(1, c1);
}
// Transferts sans figer le Z80 : SGDK l'arrete pendant toute la file DMA, ce qui coupait les echantillons ~1,4 ms par image.
// XGM2 sait attendre de lui-meme (signal IN_DMA) en continuant de jouer ; le delai lui laisse finir un acces au bus deja commence.
extern void flushQueue(u16 num);
static void vblank(void) {
    VDP_waitVBlank(TRUE);
    Z80_enableBusProtection(); waitSubTick(10);
    u16 n = DMA_getQueueSize(); if (n) { u8 inc = VDP_getAutoInc(); flushQueue(n); DMA_clearQueue(); VDP_setAutoInc(inc); }
    Z80_disableBusProtection();
    SYS_doVBlankProcessEx(IMMEDIATELY);         // defilement, etc. (file DMA deja vide)
}
// Pendant le jeu, une image terminee est publiee puis envoyee par l'interruption. Si le calcul est lourd, l'image suivante commence aussitot dans l'autre
// jeu de tampons : le retard d'une image se rattrape sur les autres au lieu de couter un balayage entier. Sinon on attend, sans latence ajoutee.
static DMAOpInfo pubQ2[DMA_QUEUE_SIZE_DEFAULT]; static DMAOpInfo* pubQ = pubQ2;
static volatile u16 pubN; static volatile u8 playing; static u16 pubV0, pubV1, pubVS, pubVB, heat; static u32 t0; static s32 cadence;
static void vint(void) {
    if (playing) {                              // rythme du PC-98 : 56,42 pas de jeu par seconde. L'avance s'accumule ; une image entiere d'avance = un balayage sans rien publier
        if (!IS_PAL_SYSTEM) cadence += 3831;    // 65536 x (1 - 56,42 / 59,92) ; en PAL (49,7 Hz) le jeu est deja plus lent
        if (!pubN) { if (cadence >= 65536) cadence -= 65536; else { dbg[5]++; res.slow++; if (cadence > -65536) cadence -= 65536; } return; }      // image en retard : elle se paie d'abord sur l'avance
        if (cadence >= 65536) { cadence -= 65536; return; }
    }
    if (!pubN) return;
    Z80_enableBusProtection(); waitSubTick(10);
    DMAOpInfo* q = dmaQueues; dmaQueues = pubQ; flushQueue(pubN); dmaQueues = q;
    vu32* c = (vu32*)VDP_CTRL_PORT; vu16* d = (vu16*)VDP_DATA_PORT;
    *(vu16*)c = 0x8F02; *(vu16*)c = 0x8400 | (pubVB >> 13); *c = VDP_WRITE_VSRAM_ADDR(0UL); *d = 0; *d = pubVS; *c = VDP_WRITE_CRAM_ADDR(0UL); *d = pubV0; *d = pubV1; *(vu16*)c = 0x8F00 | VDP_getAutoInc();
    Z80_disableBusProtection(); pubN = 0;
}
static u32 now(void) {                          // temps en lignes, compte depuis le debut des VBlank
    const u16 T = IS_PAL_SYSTEM ? 313 : 262; u16 t, v; do { t = vtimer; v = GET_VCOUNTER; } while (t != (u16)vtimer);
    return mulu(t, T) + (v >= 224 ? v - 224 : v + T - 224);
}
static void hard(void) { while (pubN); playing = FALSE; }       // avant tout acces direct au VDP : plus rien en attente
static void endPlay(void) {
    u32 e = now(); u16 T = IS_PAL_SYSTEM ? 313 : 262, l = (u16)(e - t0); if (l > 600) l = 600;
    u16 c = divu(mulu(l, 100), T); dbg[0] = c; dbg[1] = NBUL; dbg[2] = spi; dbg[3] = ctx.overwritten;
    if (c >= 88) heat = 60; else if (heat) heat--;
    while (pubN);                               // l'image precedente attend encore son balayage
    DMAOpInfo* q = dmaQueues; dmaQueues = pubQ; pubQ = q; u16 n = DMA_getQueueSize(); DMA_clearQueue();
    pubV0 = pub0; pubV1 = pub1; pubVS = pubS; pubVB = pubB; pubN = n; playing = TRUE;
    mapP = mapP == mapbuf[0] ? mapbuf[1] : mapbuf[0]; ctx.map = MAPROW0 - 1; spBuf = spBuf == spBuf2 ? vdpSpriteCache : spBuf2;
    if (!heat) while (pubN);
    if (slowMo) { hard(); u16 v = vtimer; while (vtimer == v); lastV = vtimer; } t0 = now(); frame++; JOY_update(); joyOld = joy; joy = JOY_readJoypad(JOY_1);
}
static void endFrame(void) {                    // hors du jeu : tout se fait dans le VBlank, en attendant
    hard();
    u16 v = GET_VCOUNTER, late = (u16)vtimer - lastV; // charge : lignes ecoulees depuis le debut du VBlank
    u16 lines = v >= 224 ? v - 224 : v + (IS_PAL_SYSTEM ? 89 : 38);
    dbg[0] = (late ? 100 : 0) + (lines * 100) / (IS_PAL_SYSTEM ? 313 : 262);
    dbg[1] = NBUL; dbg[2] = spi; dbg[3] = ctx.overwritten; if (late) { dbg[5]++; res.slow++; }
    vblank(); lastV = vtimer; frame++; t0 = now();
    joyOld = joy; joy = JOY_readJoypad(JOY_1);
}
static void hudRank(void) { VDP_loadTileData(hud_rank + recRank() * 112, T_RANK, 14, DMA); for (u16 i = 0; i < 7; i++) put16(HW(T_RANK + (i << 1)), 31 + i, 26); }
static void hudInit(void) {
    VDP_setTextPlane(WINDOW); VDP_setTextPalette(PAL0);
    VDP_loadTileData(ui_tiles, T_UI, 110, DMA); VDP_loadTileData(hud_digits, T_DIGIT, 20, DMA);
    VDP_loadTileData(hud_tiles, TILE_FONT_INDEX, sizeof hud_tiles / 32, DMA);      // a la place de la police simple
    for (u16 y = 0, i = 0; y < 28; y++) for (u16 x = 28; x < 40; x++) VDP_setTileMapXY(WINDOW, hud_map[i++], x, y);
    for (u16 i = 0; i < 7; i++) { VDP_setTileMapXY(WINDOW, HW(T_BARS + i), 32 + i, 22); VDP_setTileMapXY(WINDOW, HW(T_BARS + 7 + i), 32 + i, 24); }
    hudRank();
}
static void screenInit(void) {                  // ecran de jeu ; rappele apres la fin du jeu
    VDP_setHilightShadow(FALSE);
    VDP_setScreenWidth320(); VDP_setPlaneSize(32, 32, FALSE);
    VDP_setBGAAddress(VR_A); VDP_setWindowAddress(VR_WIN); VDP_setBGBAddress(VR_B);
    VDP_setHScrollTableAddress(0xC800); VDP_setSpriteListAddress(0xCC00);
    VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_PLANE); VDP_setHorizontalScroll(BG_A, 0); VDP_setHorizontalScroll(BG_B, 0);
    VDP_fillTileMapRect(WINDOW, 0x8000 | 1, 28, 0, 12, 28);     // tuile systeme 1 = couleur 1 pleine
    VDP_setWindowOnRight(6); VDP_setWindowOnTop(0);
    VDP_loadTileData(gfx_tiles, TILE_USER_INDEX, GFX_NUM_TILES, DMA);
    static const u16 noir[64] = {0}; PAL_setColors(0, noir, 64, CPU); VDP_setTextPriority(1);      // reste noir : les plans montrent encore les cartes de l'ecran precedent ; oeil() puis loadStage() mettent les couleurs
    memset(hudOld, 0xFF, sizeof hudOld); ctx.arr = bullets; ctx.map = MAPROW0 - 1; hudInit(); curPl = curSara = 0xFFFF;
}
static void faceTiles(u16 slot, u16 k) {        // portraits 64x64, a la place des ennemis (absents pendant le dialogue)
    DMA_queueDma(DMA_VRAM, (void*)((slot ? st0->bossFace : face_tiles) + k * 512), (T_ENEMY + slot * 64) * 32, 1024, 2);
}
static void drawFace(u16 slot, s16 x, s16 y) { u16 t = TA(slot ? 2 : 1, T_ENEMY + slot * 64); for (u16 i = 0; i < 4; i++) spr(x + (i & 1) * 32, y + (i >> 1) * 32, SZ(4, 4), t + i * 16); }
static void slotReset(void);
#include "dialogue.h"
// Tuiles des boulettes orientees dans le plan A : les familles demandees prennent une des places de 75 tuiles, la plus anciennement utilisee
static u16 slotMap[3][512]; static u8 slotK[3];
u32 ktab[(STAR5 << 5) + 1];                     // cases du plan A par type de boulette (famille, direction) : voir bullets.s
static void ktSet(u16 k) { u32 v = ctx.dtab[k] ? 0x80000000 | ((u32)ctx.dtab[k] & 0xFFFFFF) : 0, d = v ? 32 : 0; v |= 0x01000000UL << k; for (u32 *p = ktab + (k << 5), *e = p + 32; p < e; p++) { *p = v; v += d; } }
static void slotReset(void) {
    memset(ctx.dtab, 0, sizeof ctx.dtab); memset(ctx.duse, 0, sizeof ctx.duse); slotK[0] = slotK[1] = slotK[2] = 0xFF; for (u16 k = 0; k < 4; k++) ktSet(k); ctx.dtab[CROSS] = fix_map; ctx.dtab[STAR5] = fix_map + 16; ktab[CROSS << 5] = 0x80000000 | (u32)fix_map; ktab[STAR5 << 5] = 0x80000000 | (u32)(fix_map + 16); ctx.lasN = 0;
}
static void exImages(void) { exSet = TRUE; slotReset(); DMA_queueDma(DMA_VRAM, (void*)(dir_tiles + 288), T_DIR * 32, 36 * 16, 2); }
static void slotUpdate(void) {                  // une famille chargee par image au plus
    u16 want = 0xFF, n = stageN == EXTRA ? 2 : 3;
    for (u16 k = 0; k < 4; k++) if (ctx.duse[k].on) { ctx.duse[k].on = 0; ctx.duse[k].last = frame; if (!ctx.dtab[k]) want = k; }
    if (want == 0xFF) return;
    u16 b = 0xFF, age = 0;
    for (u16 i = 0; i < n; i++) { u16 a = slotK[i] == 0xFF ? 0xFFFF : (u16)(frame - ctx.duse[slotK[i]].last); if (a > age) { age = a; b = i; } }
    if (b == 0xFF) return;                      // toutes en service
    if (slotK[b] != 0xFF) { ctx.dtab[slotK[b]] = NULL; ktSet(slotK[b]); }
    slotK[b] = want; u16 g = (exSet ? 4 : 0) + want, t = SLOT_T(b); const u16* q = dirk_map + g * 512; u16* d = slotMap[b];
    for (u16 i = 0; i < 512; i++) { u16 v = *q++; *d++ = v ? v + t : 0; }
    DMA_queueDma(DMA_VRAM, (void*)(dirk_tiles + g * 600), t * 32, 1200, 2); ctx.dtab[want] = slotMap[b]; ktSet(want);
}
#include "bomb_data.h"
#include "bomb.h"
static void mirrorDraw(void) {                  // le fil du bouclier d'Alice, pendant que les disques se ferment
    if (bo.kind != B_ALICE || shield != 2 || !fxOk || (pic && pic != P_DONE)) return;
    u16* m = MAPROW0 + 32 + ((PX(pup[0].y) >> 3) << 5); for (u16 c = PX(pup[0].x) >> 3, e = PX(pup[1].x) >> 3; c <= e; c++) m[c] = 0x8000 | TA(2, T_MIR + 25);
}
static void runBullets(void) {
    const bool X = TRUE; const s16 d = X ? 28 : 16;      // X : boucle qui ne cache pas les boulettes, partout (FAUX : celle de la v1.3.1, un peu plus rapide ; une condition sur stageN ou rank marche aussi). d : demi-boite autour du joueur, 32 ou 20 pixels
    slotUpdate(); ctx.resDir = min(ctx.lasN, 32); ctx.lasN = 0;
    youngUpdate(); ctx.px = FX(px - d); ctx.py = FX(py - d); ctx.near = ctx.hit = ctx.graze = 0;
    if (X) {                                    // aucune boulette ne doit rester cachee : reserve de sprites pour les chevauchements ; elle monte d'un coup et redescend d'un sprite par image, sinon les kunais trembleraient entre sprite et plan
        static u16 want; u16 k = ctx.satIndex >= ctx.satMax ? ctx.satMax : ctx.need + 2; want = k > want ? k : want ? want - 1 : 0;
        ctx.need = 0; ctx.reserve = max(want, 14); ctx.flip = frame & 1 ? 0x6000 : 0; ctx.bomb = bombT | pic;
    }
    ctx.sat = spBuf + 1; ctx.satIndex = 1; ctx.satMax = 78 - min(others, 60);      // sprite 0 = hitbox, devant tout
    if (X) { ctx.satPrio = ctx.satMax; ctx.satMax -= min(ctx.prio + 2, 14); ctx.prio = 0; }      // pres du joueur, sprites d'abord : places gardees selon l'image precedente
    void (*const run)(void) = X ? bullets_run_extra : bullets_run;
    u16 n = ctx.count; ctx.arr = young; ctx.count = ny; run();
    ctx.arr = bullets; ctx.count = n; run();
}
typedef struct { const u8 *mus, *musBoss; u16 midT; void (*midStart)(void); void (*bossStart)(void); } StageRun;
static const StageRun runs[N_STAGES] = {
    {mus_stage, mus_sara, 2500, midStart, saraStart},
    {mus_stage2, mus_louise, 2750, mid2Start, louiseStart},
    {mus_stage3, mus_alice, 5750, mid3Start, aliceStart},
    {mus_stage4, mus_duo, 3900, mid4Start, duoStart},
    {mus_stage5, mus_yumeko, 4800, mid5Start, yumekoStart},
    {mus_stage6, mus_shinki, 0xFFFF, NULL, shinkiStart},
    {mus_stage7, mus_exalice, 5800, mid6Start, exaliceStart},
};
// Partie perdue : jeu fige et assombri, la musique continue. Regles de TH05 : 3 continues, reprise sur place, score a zero, puissance au minimum
// mais 5 objets "pleine puissance" (ceux que l'original lache a la derniere vie). Vrai = on continue.
static void blackOut(void) {                    // fin du dernier niveau : l'ecran entier s'eteint
    hard(); static u16 c[64]; PAL_getColors(0, c, 64); for (u16 k = 0; k < 8; k++) { for (u16 i = 0; i < 64; i++) { u16 o = 0; for (u16 h = 1; h <= 9; h += 4) { u16 v = (c[i] >> h) & 7; if (v) o |= (v - 1) << h; } c[i] = o; } DMA_queueDma(DMA_CRAM, c, 0, 64, 2); for (u16 w = 0; w < 8; w++) endFrame(); }
}
static void goShow(void) { seUpdate(); DMA_queueDma(DMA_VRAM, MAPROW0 + 32, VR_A, 28 * 32, 2); endFrame(); }
static void goBase(void) { u16* c = mapP; memcpy(c, c == mapbuf[0] ? mapbuf[1] : mapbuf[0], sizeof mapbuf[0]); }      // l'image figee, boulettes comprises
static void goWipe(bool open) {                 // sub_F906 et sub_F896 : des carres se ferment en 32 images, se rouvrent en 36 ; les boulettes, dans le meme plan, sont couvertes a mi-parcours
    for (u16 f = 0; f < (open ? 36 : 33); f++) {
        s16 k = open ? 8 - (f >> 2) : f >> 2; if (k > 7) k = 9; if (!(f & 3) && k && k < 8) ovPut(ov_fade[k], ovFade, 1);
        goBase(); u16 v = k >= 8 ? 0x8001 : ovFade; if (k >= 8 || k) { u16* m = MAPROW0 + 32; for (u16 y = 0; y < 28; y++, m += 4) for (u16 x = 0; x < 28; x++, m++) if (k > 3 || !*m) *m = v; }
        goShow();
    }
}
static u16 goT(u16 i) { return 0x2000 | (i < 6 ? ovSpark[i] : 0x8000 | ovTile(ovN + i - 6)); }      // places libres : etincelles des titres, puis la fin des trous
static u16 goText(u16 k, const char* s, u16 x, u16 y, bool on) {      // en vert (k : premiere tuile) ; on : en negatif sur fond vert, comme TX_REVERSE ; les cinq langues : lettres de fontT
    u16* m = MAPROW0 + (y + 1) * 32 + x; for (; *s; s++, m++) if (*s != ' ') *m = on ? goT(k++) : fontT[*s - 32]; return k;
}
static u16 goTiles(u16 k, const char* s, bool neg) {
    TileSet* ts = fontGet(); const u32* p = (const u32*)ts->tiles; const Accent* a = lang_acc[lang]; static u32 t[24][8];
    for (; *s; s++) if (*s != ' ') {
        const u32* g = p + (*s - 32) * 8; for (const Accent* q = a; q && q->c; q++) if (q->c == *s - 32) g = q->t;
        u32* d = t[k]; if (neg) for (u16 y = 0; y < 8; y++) { u32 m = g[y]; m |= m >> 1; m |= m >> 2; m &= 0x11111111; d[y] = 0x44444444 ^ (m * 5); } else glyphShade(g, d, 4);
        ovPut(d, goT(k++), 1);
    }
    MEM_free(ts); return k;
}
static bool gameOver(void) {                    // sub_F976 : fermeture, ecran assombri de moitie, le G traverse l'ecran et revient, puis le menu de continue
    picOff(); hard(); u16 old[64], dim[64], left = stageN == EXTRA ? 0 : CONTINUES - contN, cur = left ? 0 : 1; const char* s = tx(K_OVER); char g[2] = {*s, 0};
    PAL_getColors(0, old, 64); for (u16 i = 0; i < 64; i++) dim[i] = i == 1 || i == 15 ? old[i] : (old[i] >> 1) & 0x0666;
    dim[16 + 4] = 0x00E0; ovMode = OV_NONE; dbg[7] = 0xBE00;
    goWipe(FALSE); DMA_queueDma(DMA_CRAM, dim, 0, 64, 2); goWipe(TRUE);
    s16 e = (28 - (s16)strlen(s)) >> 1; for (s16 x = 27; x > 2; x--) { goBase(); text(g, x, 12); goShow(); } for (s16 x = 2; x < e; x++) { goBase(); text(g, x, 12); goShow(); }
    goBase(); textC(s, 12); dbg[7] = left ? 0xBE01 : 0xC000; do goShow(); while (joy & (BTN_OK | BTN_BOMB)); do goShow(); while (!(joy & ~joyOld & (BTN_OK | BTN_BOMB)));
    if (left) {
        dbg[7] = 0xBE02; const char *y = tx(K_YES), *n = tx(K_NO); char c[20]; strcpy(c, tx(K_CRED)); u16 l = strlen(c); c[l] = ' '; c[l + 1] = '0' + left; c[l + 2] = 0; u16 kn = goTiles(0, y, TRUE), kc = goTiles(kn, n, TRUE), kz = goTiles(kc, c, FALSE); (void)kz;
        for (u16 pr = 0; !(pr & BTN_OK);) {
            goBase(); textC(tx(K_CONT), 10); goText(0, y, (28 - strlen(y)) >> 1, 13, !cur); goText(kn, n, (28 - strlen(n)) >> 1, 15, cur); goText(kc, c, (28 - strlen(c)) >> 1, 22, TRUE);
            dbg[7] = 0xC000 | left; goShow(); pr = joy & ~joyOld; if (pr & (BUTTON_UP | BUTTON_DOWN)) cur ^= 1; if (pr & BTN_SLOW) { cur = 1; break; }
        }
    }
    dbg[7] = 0xBE02; goWipe(FALSE);
    if (cur) { XGM2_fadeOutAndStop(68); blackOut(); return FALSE; }
    DMA_queueDma(DMA_CRAM, old, 0, 64, 2); goWipe(TRUE); goBase(); hard(); if (lang == JP) { jReset(ovN, 2); for (u16 i = 0; i < 3; i++) jLoad(stage_titles[lang][stageN][i]); }      /* les lettres vertes ont pris la place des signes des titres */ if (!slowOn && hiInsert("CONTINUE", stageN + 1) < PLACES) { hiSave(); lastV = vtimer; } contN++; res.best = max(res.best, score); score = contN; lives = LIVES0; bombs = BOMBS0; power = 1; dream = 1; over = 0; respawn(); clearT = 0; inv = 152; slotReset();
    DMA_queueDma(DMA_CRAM, old, 0, 64, 2); endFrame(); joyOld = joy; lastV = vtimer; return TRUE;
}
// Pause : l'image reste en place sous le menu. Haut ou bas change de choix, le tir valide, Start reprend toujours. Vrai = retour a l'ecran titre, sans enregistrer le score.
static void pzText(u16 k, u16 y, bool on) {
    const char* s = tx(P_PAUSE + k); u16 n = tlen(s), *m = MAPROW0 + (y + 1) * 32 + ((28 - n) >> 1);
    for (u16 i = 0; i < n; i++, m++) { *m = lang == JP ? 0x8000 | ovTile(ovJ + k * 2 + i + (on ? 6 : 0)) : on ? fontT[s[i] - 32] : ovY[s[i] - 32]; if (on) m[32] = ovLine; }
}
static bool pauseMenu(void) {
    hard();                                     // la musique et les bruitages en cours continuent, comme dans l'original
    u16 *cur = MAPROW0, *old = cur - mapP + (mapP == mapbuf[0] ? mapbuf[1] : mapbuf[0]), k = 0, pr; joyOld = joy;
    do {
        memcpy(cur + 32, old + 32, 28 * 64); pzText(0, 11, FALSE); pzText(1, 13, !k); pzText(2, 15, k);
        dbg[7] = 0xB000 | k; DMA_queueDma(DMA_VRAM, cur + 32, VR_A, 28 * 32, 2); endFrame();
        pr = joy & ~joyOld; if (pr & (BUTTON_UP | BUTTON_DOWN)) k ^= 1; if (pr & BUTTON_START) k = 0;
    } while (!(pr & (BUTTON_START | BTN_SHOT)));
    joyOld = joy; if (!k) return FALSE;
    XGM2_stop(); blackOut(); quitG = 1; return TRUE;
}
// Demos de TH05 : les touches enregistrees par ZUN sont rejouees (gen/demos.py). Un bouton rend la main ; la croix ne fait rien, comme dans l'original.
#include "demo_data.h"
static const u8* demoP; static u16 demoC;
static bool demoStep(void) {                    // vrai si la demo s'arrete ; sinon remplace la manette
    if (joy & (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_START)) return TRUE;
    if (!demoC) { if (!*demoP) return TRUE; demoC = *demoP; demoP += 2; } demoC--; u8 k = demoP[-1];
    joy = (k & 1 ? BUTTON_UP : 0) | (k & 2 ? BUTTON_DOWN : 0) | (k & 4 ? BUTTON_LEFT : 0) | (k & 8 ? BUTTON_RIGHT : 0) | (k & 16 ? BTN_BOMB : 0) | (k & 32 ? BTN_SHOT : 0) | (k & 64 ? BTN_SLOW : 0); return FALSE;
}
#include "oeil.h"
static bool playStage(u16 n) {                  // vrai si le niveau est termine
    const StageRun* R = &runs[n]; points0 = points; graze0 = graze;
    memset(en, 0, sizeof en); memset(items, 0, sizeof items); memset(booms, 0, sizeof booms); memset(gath, 0, sizeof gath); fogClear(); decN = 0; memset(circ, 0, sizeof circ); memset(hits, 0, sizeof hits); memset(spk, 0, sizeof spk); gatherInit(); nShots = 0;
    stageT = 0; bombT = 0; others = 20; bossPhase = 0; over = quitG = 0; u16 endT = 0, state = 0, deadT = 0; gatherR = 0;
    missT = lockT = 0; clearT = pull = 0; dropN = random() & 15; popF = 0; memset(pn, 0, sizeof pn); pnK = 0; kills = 0; flash = 0; las.on = lasFz = 0; bo.kind = B_NONE; bo.dying = 0; testJump = 0; seCur = seF = 0; memset(tr, 0, sizeof tr); shield = 0; memset(pup, 0, sizeof pup); pellet = KIND(SMALL, PALE); dlgBase = 0; memset(rib, 0, sizeof rib); memset(ball, 0, sizeof ball); memset(sw, 0, sizeof sw);
    ctx.count = ny = 0; ctx.overwritten = 0; dbg[5] = 0; resetPlayer(); hard(); ovBlack(); oeil(); ovBlack(); loadStage(n); ovLoad(); if (!demoN) for (u16 i = 0; i < 3; i++) jLoad(stage_titles[lang][n][i]); ovMode = OV_IN; ovF = 0; dimmed = FALSE; slowMo = shake = blast = bigF = big.t = md.t = ex[0].t = ex[1].t = gatherQ = 0; VDP_setHorizontalScroll(BG_A, 0); VDP_setHorizontalScroll(BG_B, 0); shotPhase = 0; slotReset(); VDP_loadTileData(fix_tiles, 1998, sizeof fix_tiles / 32, DMA);
    VDP_loadTileData(chr_tiles + chr * 160, T_SHOT, 20, DMA); VDP_loadTileData(hit_tiles + chr * 64, T_HIT, 8, DMA); VDP_loadTileData(dir_tiles, T_DIR, 36, DMA); exSet = FALSE;
    wave = st0->waves; if (!demoN) mPlay(R->mus); endFrame(); joyOld = joy; lastV = vtimer;      // endFrame : applique les defilements laisses par les menus
    while (TRUE) {
        if (demoN && demoStep()) return FALSE;
        u16 pr = joy & ~joyOld;
        if ((pr & BUTTON_START) && over != 1 && pauseMenu()) return FALSE;
        touch = FALSE;
        if (!over) {
            stageT++; if (!state) res.std++; if (!(stageT & 4095)) perf(1); if (state == 0) { if (n == 1) sky(); if (n != 1 || openT) bgScroll(); else scrollDelta = 0; } else if (n == 1 && openT && (bbOn ? !bossPhase || (bossPhase == 1 && bo.f < 32) : bo.dying && bo.f > 32)) sky();
            if (testJump == 1 && R->midStart) { testJump = 0; stageT = R->midT; while (wave->frame < R->midT) wave++; }
            if (testJump == 2) { testJump = 0; scEnd = 1; wave = st0->waves; while (wave->frame != 0xFFFF) wave++; bo.kind = B_NONE; }
            if (stageT == R->midT && state == 0) { R->midStart(); curSara = 0xFFFF; }
            while (wave->frame <= stageT && wave->frame != 0xFFFF) { if (!bo.kind && wave->frame == stageT) spawnEnemy(wave); wave++; }
            if (state == 0 && scEnd && !bo.kind) {  // fin du defilement : boss
                state = 1; if (n == 1 && !openT) { setTone(0); pal0 = 0; } bossTiles(); R->bossStart(); curSara = 0xFFFF; others = 20;
                if (!dialog(dlgPage(chr * 2), R->musBoss)) mPlay(R->musBoss); if (n == 5) bossMapNow(); lastV = vtimer; dbg[5] = 0; ovMode = OV_BOSS; ovF = 0;
            }
        }
        if (over != 1) player();
        enemies();
        switch (bo.kind) {
        case B_MID: midUpdate(); break;   case B_MID2: mid2Update(); break;
        case B_SARA: saraUpdate(); break; case B_LOUISE: louiseUpdate(); break;
        case B_MID3: mid3Update(); break; case B_ALICE: aliceUpdate(); break;
        case B_MID5: mid5Update(); break; case B_YUMEKO: yumekoUpdate(); break; case B_SHINKI: shinkiUpdate(); break;
        case B_MID6: mid6Update(); break; case B_EXALICE: exaliceUpdate(); break;
        case B_MID4: mid4Update(); break; case B_DUO: duoUpdate(); break; case B_YUKI: case B_MAI: soloUpdate(); break;
        }
        entrance(); darts(); gatherUpdate(); fogUpdate();
        if (over == 2) {                        // dialogue de fin, puis bonus : la partie continue, assombrie ; 416 images plus tard, fondu vers le niveau suivant
            hard(); if (n != 5) dialog(dlgPage(dlgBase + chr * 2 + 1), NULL); over = 3; endT = 0; lastV = vtimer; stageBonus(n, min(points - points0, 999), graze - graze0, beaten); dimAll(); ovMode = OV_NONE;
            slotReset(); if (lang == JP) { jReset(SLOT_T(0), 0); for (u16 i = 0; i < blN; i++) jLoad(bl[i]); } bonusInk();
        }
        if (!over && zako) { u8 n = (zako >= 8 ? 80 : 144 - zako * 8) - stageN * 16; if (n > 144 || n < 4) n = 4; if (modu(stageT, n) == 0) addDream(1); }   // regle de TH05 : de plus en plus vite d'un niveau a l'autre
        dotOff = ovMode == OV_OUT || ovMode == OV_BLACK; map_clear(MAPROW0); bombPic(); mirrorDraw();
        runBullets(); pnDraw(); popDraw(); decDraw(); circDraw(); hitboxSprite();
        if (ctx.graze && !over && !inv && graze - graze0 < 999) { ctx.graze = min(ctx.graze, 999 - (graze - graze0)); graze += ctx.graze; for (u16 i = min(ctx.graze, 2) * 2; i--;) spark(FX(px), FX(py), rnd(), 0); PTS(mulu(ctx.graze, stageN == EXTRA ? 500 : RK(25, 50, 100, 200))); }
        sp = ctx.sat; spi = ctx.satIndex; dynTiles(); draw(); others = spi - ctx.satIndex; if (pic == P_SHOW) bombSprites(); else { drawStars(); drawLines(); } explDraw(); fxDraw();
        if ((ctx.hit || touch) && !inv && !triche && !over && !missT) hitPlayer();
        if (over == 3) {
            bonusText();
            endT++; if (endT > 90 && endT < 416 && (pr & BTN_SHOT)) endT = 416;      // le tir abrege l'affichage du bonus
            if (endT == 416) { XGM2_fadeOutAndStop(n + 1 >= EXTRA ? 60 : 72); if (n + 1 >= EXTRA) { blackOut(); return TRUE; } ovMode = OV_OUT; ovF = 0; }
            if (XGM2_isProcessingFade() && !XGM2_doVBlankFadeProcess()) VBlankProcess &= ~PROCESS_XGM2_FADE_TASK;      // le fondu de la musique avance avec celui de l'ecran
            if (ovMode == OV_BLACK && endT > 416 + 76) { overlay(); flush(TRUE); endPlay(); hard(); while (XGM2_isProcessingFade()) endFrame(); return TRUE; }
        }
        overlay();
        if (!recNew && score > hiTop) { recNew = 1; popup("HiScore Entry!!", 0); }
        res.frames++; res.stage[n] = score; dbg[4] = stageT; dbg[7] = (bo.kind << 8) | bossPhase; dbg[6] = bo.hp; seUpdate(); SYS_disableInts(); hud(); if (slowOn && !(stageT & 1) && NBUL >= 28 + rank * 5) { cadence += 65536; res.slow++; } SYS_enableInts(); flush(TRUE); endPlay();      // Slow Mode : seuil de TH05 (42 + 8 par rang) ramene aux deux tiers, comme nos salves allegees ; une image sur deux dure un balayage de plus, compte comme ralentissement
        if (over == 1 && ++deadT == 8) { deadT = 0; if (demoN || !gameOver()) return FALSE; }
    }
}
#pragma GCC push_options
#pragma GCC optimize("Os")      // ecrans hors combat : en taille, la ROM est pleine
#include "ending.h"
#pragma GCC pop_options
#pragma GCC push_options
#pragma GCC optimize("Os")      // ecrans hors combat : en taille, la ROM est pleine
#include "regist.h"
#pragma GCC pop_options
#pragma GCC push_options
#pragma GCC optimize("Os")      // ecrans hors combat : en taille, la ROM est pleine
volatile u16 demoNum; volatile u16 dSeed[4] = {318, 318, 318, 318};      // hasard de depart de chaque demo
static void playDemo(void) {                    // regles de TH05 : Lunatic, rang interne 40, pleine puissance, 3 vies ; la musique du titre continue
    static const u8 S[4] = {3, 1, 2, 4}; u16 d = demoNum & 3, r0 = optRank; demoNum = d + 1; chr = d; startStage = S[d]; optRank = rank = R_LUNATIC;
    memset(&res, 0, sizeof res); contN = 0; hiTop = hi[R_LUNATIC][chr][0].score; maxB = 240; recNew = 1; ex6 = TRUE; slowOn = optSlow; lives = LIVES0; bombs = BOMBS0; graze = 0; score = 0; dream = 1; points = 0; pfItems = 0; overflow = 0; playperf = 40; power = POWER_MAX;
    hudRank(); demoN = d + 1; demoP = demo_rec[d]; demoC = 0; frame = 0; joy = joyOld = 0; setRandomSeed(dSeed[d]);
    playStage(startStage); blackOut(); demoN = 0; over = 0; optRank = r0; startStage = 0; joyOld = joy = 0xFFFF;
}
#include "title.h"
#include "salle.h"
#include "bilan.h"
#include "generique.h"
#pragma GCC pop_options
static void game(void) {
    memset(&res, 0, sizeof res); contN = 0; miss0 = bombs0 = 0; hiTop = hi[recRank()][chr][0].score; rank = startStage == EXTRA ? R_NORMAL : optRank; maxB = rank >= R_HARD ? 240 : MAX_BULLETS; recNew = 0;
    ex6 = startStage == EXTRA; slowOn = optSlow && !ex6; lives = LIVES0; bombs = BOMBS0; graze = 0; score = 0; dream = 1; points = 0; pfItems = 0; overflow = 0; playperf = RK(32, 32, 44, 48); power = max(1, min(startStage * (POWER_MAX / 2), POWER_MAX));   // 3 vies en tout ; depart direct au niveau 2 : puissance moyenne ; ensuite : pleine
    hudRank();
    bool ex = startStage == EXTRA; if (ex) power = 1;                                                 // regles de TH05 : puissance au minimum
    if (testJump == 4) contN = 1;
    if (testJump < 3) for (u16 n = startStage; n < (ex ? N_STAGES : EXTRA); n++) if (!playStage(n)) { if (quitG) return; slowF = res.slow; regist(TRUE, FALSE); lost = 1; biScreen(); lost = 0; screenInit(); return; }       // testJump 3, 4 : test de la bonne fin, de la mauvaise
    testJump = 0; slowF = res.slow; ending(); if (ex) { allcast(); biScreen(); } else staffroll(); regist(TRUE, TRUE);
}
int main(bool hard) { VDP_setEnable(FALSE); screenInit(); PAL_setColor(0, 0); XGM2_loadDriver(TRUE); SYS_setVIntCallback(vint); for (u16 a = 0; a < 256; a++) { v72[a].x = (mul16(sin_tab[a + 64], 167) >> 8) & ~1; v72[a].y = mul16(sin_tab[a], 167) >> 8; } hiLoad(); langLoad(); lastV = vtimer; zunSoft(); tStart(TRUE);
    while (TRUE) {
        if (!title()) continue;
        if (!selectChara()) { tStart(FALSE); continue; }
        game(); over = 0; tStart(TRUE);
    }
    return 0;
}
