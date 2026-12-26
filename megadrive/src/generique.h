// Generique de TH05 (staffroll_animate) : l'espace est une fenetre qui s'allonge, part a gauche puis passe a droite, les textes et le bilan prennent l'autre cote.
// Coordonnees PC-98 (1/16 de pixel autour du centre de la fenetre), affichees a la moitie. Donnees : gen/generique.py. Inclus par main.c, apres bilan.h.
// Plan A : bord noir devant les sprites, textes ; plan B : bleu de l'espace derriere eux. Bilan et scores : plan A, defilant par colonnes ; bas de page dans le plan B.
#include "generique_data.h"
#define G_NP   64
#define G_NE   16                               // groupes de trois etoiles
#define G_NT   8
#define PX(v)  ((s16)((v) * 16))
#define T_GEN  TILE_USER_INDEX
#define T_GORB (T_GEN + 2)
#define T_GCIR (T_GORB + 16)
#define T_GTR  (T_GCIR + 32)
#define T_GPT  (T_GTR + 32)
#define T_GET  (T_GPT + 6)
#define T_GBD  (T_GEN + N_GENSPR)               // neuf cases du bord de la fenetre
#define T_GTX(s) (T_GBD + 9 + (s) * GEN_TX)     // deux textes a la fois, tuiles rangees par colonnes
#define T_GPG(p) (T_GTX(2) + (p) * BI_W * BI_H) // bilan, scores par niveau
_Static_assert(T_GPG(2) <= VR_A / 32, "tuiles du generique");
typedef struct { s16 x, y, vx, vy, speed; u8 a, cel, on, dir; } Part;
#define gP  ((Part*)young)                      // tampons empruntes au jeu
#define gM  ((u16*)fog)                         // plan A, 64x32
_Static_assert(sizeof young >= G_NP * sizeof(Part) && sizeof fog >= 4096, "tampons du generique");
typedef struct { s16 x, y; } GPos;
static GPos gS[G_NE], gTr[G_NT]; static struct { s16 x, y, vx, vy; u8 on, r, cel; } gO;      // etoiles, trainee, orbe (r : rayon a la naissance)
static s16 gCx, gCy, gWx, gWw, gWh, gOff; static u16 gT, gV, gE, gNp; static u8 gRain, gDirty, gPage, gRows, gSkip, gOsc, gTone; static u16 gGeo[4];
static struct { u8 id, st; s16 n; u16 cnt; } gX[2];
#define NUL (-0x7FFF)

// ------------------------------------------------------------------ fenetre et plan A
static void gPlane(void) {
    static u32 bd[72]; s16 L = (gWx - (gWw >> 1)) >> 1, R = (gWx + (gWw >> 1)) >> 1, T = 12 + ((200 - (gWh >> 1)) >> 1), B = 12 + ((200 + (gWh >> 1)) >> 1);
    if (L != gGeo[0] || R != gGeo[1] || T != gGeo[2] || B != gGeo[3]) {
        if ((L ^ gGeo[0]) >> 3 || ((R - 1) ^ (gGeo[1] - 1)) >> 3 || (T ^ gGeo[2]) >> 3 || ((B - 1) ^ (gGeo[3] - 1)) >> 3) gDirty = 1;
        gGeo[0] = L; gGeo[1] = R; gGeo[2] = T; gGeo[3] = B; u32* d = bd;
        for (u16 r = 0; r < 3; r++) for (u16 c = 0; c < 3; c++) {
            u32 m = c == 0 && (L & 7) ? ~(0xFFFFFFFFUL >> ((L & 7) << 2)) : c == 2 && (R & 7) ? 0xFFFFFFFFUL >> ((R & 7) << 2) : 0; m &= 0x11111111;
            for (u16 y = 0; y < 8; y++) *d++ = (r == 0 && y < (T & 7)) || (r == 2 && (B & 7) && y >= (B & 7)) ? 0x11111111 : m;
        }
        DMA_queueDma(DMA_VRAM, bd, T_GBD * 32, 144, 2);
    }
    if (!gDirty) return; gDirty = 0;
    const u16 no = 0x8000 | T_GEN; s16 cl = L >> 3, cr = (R - 1) >> 3, rt = T >> 3, rb = (B - 1) >> 3; u16* d = gM;
    for (s16 y = 0; y < 32; y++, d += 24) for (s16 x = 0; x < 40; x++) {
        if (gPage && x < 24) { *d++ = 0; continue; }
        *d++ = x < cl || x > cr || y < rt || y > rb ? no : 0x8000 | (T_GBD + (y == rt ? 0 : y == rb ? 6 : 3) + (x == cl ? 0 : x == cr ? 2 : 1));
    }
    for (u16 s = 0; s < 2; s++) if (gX[s].st > 1 && gX[s].id != 10) {
        const GenText* g = &gen_text[gX[s].id];
        for (u16 x = 0; x < g->w; x++) if (g->x + x < cl || g->x + x > cr) for (u16 y = 0; y < g->h; y++) gM[(g->y + y) * 64 + g->x + x] = TA(1, 0x8000 | (T_GTX(s) + x * g->h + y));
    }
    if (gPage) for (u16 v = 0; v < BI_H * 2 + 1; v++) {      // rangees visibles des deux pages : la seconde suit la premiere, 176 pixels plus bas
        s16 y = (v + 2) * 8 - gOff; if (y < 9 || y > 180 || v == BI_H) continue; u16 p = v > BI_H, r = p ? v - BI_H - 1 : v; if (!p && r >= gRows) continue;
        u16* q = gM + ((v + 2) & 31) * 64 + 1; for (u16 x = 0; x < BI_W; x++) *q++ = TA(1, 0x8000 | (T_GPG(p) + r * BI_W + x));
    }
    DMA_queueDma(DMA_VRAM, gM, VR_A, 2048, 2);
}
// ------------------------------------------------------------------ textes : decouverts puis recouverts de droite a gauche, sept trames, une colonne toutes les quatre images
static void gCols(u16 s, s16 n, bool out) {
    const GenText* g = &gen_text[gX[s].id]; s16 a = -1, b = 0; u32* d0 = ePix + s * 640, *d = d0;
    for (s16 x = 0; x < g->w; x++) {
        s16 v = out ? n - (g->w - 1 - x) : n - x; if (v < -1 || v > 7) continue; if (a < 0) a = x; b = x + 1;
        for (u16 y = 0; y < g->h; y++) {
            s16 k = gen_map[g->map + y * g->w + x]; const u32* t = gen_tiles + ((u32)(u16)k << 3);
            for (u16 i = 0; i < 8; i++) { u32 m = v < 0 ? 0 : v > 6 ? ~0UL : gen_mask[v][i]; *d++ = k < 0 ? 0x11111111 : (t[i] & ~m) | (0x11111111 & m); }
        }
    }
    if (a >= 0) DMA_queueDma(DMA_VRAM, d0, (T_GTX(s) + a * g->h) * 32, (b - a) * g->h * 16, 2);
}
static bool gText(u16 s, u8 id, u16 end) {      // vrai quand le texte a disparu
    typeof(gX[0])* t = &gX[s]; const GenText* g = &gen_text[id];
    switch (t->st) {
    case 0: {
        t->id = id; memset(bullets, 0x11, 2112); u16 n = g->w * g->h, h = min(n, 66); DMA_queueDma(DMA_VRAM, bullets, T_GTX(s) * 32, h * 16, 2); if (n > h) DMA_queueDma(DMA_VRAM, bullets, (T_GTX(s) + h) * 32, (n - h) * 16, 2);
        t->st = 1; break; }
    case 1:
        t->st = 2; t->n = g->w + 7; t->cnt = 0; gDirty = 1;
        if (id == 10) { gPage = 1; for (u16 y = 0; y < 28; y++) for (u16 x = 0; x < 24; x++) VDP_setTileMapXY(BG_B, x >= g->x && x < g->x + g->w && y >= g->y && y < g->y + g->h ? TA(1, 0x8000 | (T_GTX(s) + (x - g->x) * g->h + y - g->y)) : 0x8000 | T_GEN, x, y); }
        break;
    case 2: if (!(++t->cnt & 3)) { gCols(s, --t->n, FALSE); if (t->n < 0) { t->st = 3; t->n = 0; t->cnt = 0; } } break;
    case 3: if (gT < end) break; if (!(++t->cnt & 3)) { gCols(s, t->n, TRUE); if (++t->n > g->w + 7) { t->st = 0; gDirty = 1; return TRUE; } } break;
    }
    return FALSE;
}
// ------------------------------------------------------------------ mouvements
static s16 gRnd(s16 w) { return (s16)(random() % (u16)w) * 16 - w * 8; }
static void gSparkle(Part* p, u16 speed) {      // part de l'orbe, a 12 pixels du centre, vers le bas
    p->on = 1; p->cel = 0; p->a = random() & 127; p->speed = speed; vel(&p->x, &p->y, p->a, 192); p->x += gO.x; p->y += gO.y; vel(&p->vx, &p->vy, p->a, speed);
}
static __attribute__((optimize("O2", "no-tree-loop-distribute-patterns"), noinline)) void gMove(void) {
    const s16 bw = gWw * 8 + 64, bh = gWh * 8 + 64;
    for (Part* p = gP; p < gP + G_NP; p++) if (p->on) {
        p->x += p->vx - gCx; p->y += p->vy - gCy;
        if (!gRain) { if (p->x <= -bw) p->x += bw * 2; else if (p->x >= bw) p->x -= bw * 2; if (p->y <= -bh) p->y += bh * 2; else if (p->y >= bh) p->y -= bh * 2; continue; }
        if (!--p->speed) { p->on = 0; continue; }
        if (p->speed <= 35) { if (p->speed % 7 == 0 && p->cel < 5) p->cel++; }
        vel(&p->vx, &p->vy, p->a, p->speed);
    }
    for (u16 i = 0; i < G_NT; i++) if (gTr[i].x != NUL) { gTr[i].x -= gCx; gTr[i].y -= gCy; if (gTr[i].y < -PX(400) || gTr[i].y > PX(400) || gTr[i].x > PX(700)) gTr[i].x = NUL; }
    const s16 ew = gWw * 8 + PX(32), eh = gWh * 8 + PX(32);
    for (u16 i = 0; i < G_NE; i++) {
        GPos* e = &gS[i]; e->x -= i & 1 ? gCx / 2 : gCx; e->y -= i & 1 ? gCy / 2 : gCy;
        if (!gCx) { if (e->x <= -ew || e->x >= ew) { e->x = gRnd(gWw); e->y = eh; } } else if (e->x <= -ew) e->x = ew - 1; else if (e->x >= ew) e->x = 1 - ew;
        if (e->y <= -eh) e->y = eh - 1; else if (e->y >= eh) e->y = 1 - eh;
    }
    if (gO.on) {
        gO.x += gO.vx - gCx; gO.y += gO.vy - gCy;
        if (gO.r >= 16 && (gT & 1)) { gSparkle(&gP[gNp], 48); if (++gNp == G_NP) gNp = 0; if (gO.vy < 180) gO.vy++; }
    }
    if (gT % 3 == 0) { for (u16 i = G_NT - 1; i; i--) gTr[i] = gTr[i - 1]; gTr[0].x = gO.on ? gO.x : NUL; gTr[0].y = gO.y; }
}
static inline __attribute__((always_inline)) void gSpr(s16 x, s16 y, u16 d, u16 size, u16 attr) {      // d : demi-cote ; hors de la fenetre, rien
    x = (x >> 5) + (gWx >> 1) - d; y = (y >> 5) + 112 - d; s16 w = d * 2;
    if (spi >= 80 || x <= (s16)gGeo[0] - w || x >= (s16)gGeo[1] || y <= (s16)gGeo[2] - w || y >= (s16)gGeo[3]) return;
    spi++; sp->y = y + 128; ((u16*)sp)[1] = (size << 8) | spi; sp->attribut = attr; sp->x = x + 128; sp++;
}
static __attribute__((optimize("O2"), noinline)) void gDraw(void) {                       // le premier sprite est devant
    sp = vdpSpriteCache; spi = 0;
    for (Part* p = gP; p < gP + G_NP; p++) if (p->on) gSpr(p->x, p->y, 4, 0, T_GPT + p->cel);
    if (gO.on) gSpr(gO.x, gO.y, 8, SZ(2, 2), gO.r >= 16 ? T_GORB + ((gO.cel++ >> 2) & 3) * 4 : T_GCIR + (gO.r >> 1) * 4);
    for (u16 i = 0; i < G_NT; i++) if (gTr[i].x != NUL) gSpr(gTr[i].x, gTr[i].y, 8, SZ(2, 2), T_GTR + (G_NT - 1 - i) * 4);
    for (u16 i = 0; i < G_NE; i++) gSpr(gS[i].x, gS[i].y, 16, SZ(4, 4), (T_GET + (i & 3) / 2 * 16 + (i & 1) * 32) | (i & 4) << 9 | (i & 8) << 9);
    dbg[2] = spi;
    if (!spi) { vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; spi = 1; } else ((u16*)&vdpSpriteCache[spi - 1])[1] &= 0xFF00;
    DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, spi * 4, 2);
}
static void gFrame(void) {
    gMove(); gPlane(); gDraw(); dbg[4] = gT; dbg[7] = 0xE000 | (gPage && gRows == BI_H && gE >= 400 ? 2 + (gOff == 176) : 0); endFrame(); gT++;
    if (!gPage && (joy & ~joyOld & BUTTON_START)) gSkip = 1;      // raccourci : droit au bilan
}
static bool gVirage(void) {                     // sub_D931 : la camera rattrape l'orbe, la fenetre s'allonge et part a gauche, puis l'orbe vire ; vrai une fois la fenetre en place
    u16 c = ++gV; if (c < 80) return FALSE;
    if (c < 176) gCy++; else if (c < 344) gCy += gT & 1;
    else if (!(gT & 15)) { if (!gOsc) { if (++gCy > 182) gOsc = 1; } else if (--gCy < 178) gOsc = 0; }
    if (c < 234) return FALSE;
    if (c < 512) { s16 k = c - 234; gWx = 320 - max(0, k - 88); gWw = 384 - (k >> 1); gWh = 320 + (k >> 3); return FALSE; }
    if (c > 30000) gV = 29000;
    if (c >= 992 && c <= 1024) gO.vx--; if (c >= 1008 && c <= 1040) gCx--; return TRUE;
}
static bool gChute(void) {                      // sub_DAD7 : apres l'eclatement la chute s'inverse, une pluie d'eclats se balance ; vrai une fois la fenetre a droite
    u16 c = ++gV; if (gCx < 0) gCx += gT & 1;
    if (c < 32) return FALSE;
    if (c < 128) gCy--; else if (c < 308) gCy -= gT & 1;
    else {
        if (gWx + (gWw >> 1) < 630) gWx += 4; gRain = 0;
        if (!(c & 7) && gNp < G_NP - 1) { Part* p = &gP[gNp++]; p->on = 1; p->speed = 8 + random() % 24; p->a = 0x20 + (random() & 63); p->cel = random() % 6; p->x = gRnd(gWw); p->y = -gWh * 8 - 63; p->dir = p->a >= 0x40; }
        for (Part* p = gP + (c & 7); p < gP + G_NP; p += 8) if (p->on) {      // un huitieme des eclats par image : chacun tourne toutes les 8 images
            if (!p->dir) { if (++p->a >= 0x60) p->dir = 1; } else if (--p->a <= 0x20) p->dir = 0; vel(&p->vx, &p->vy, p->a, p->speed);
        }
        if (c >= 30000) gV = 29992;
    }
    if (c == 58 || c == 204) { ePal[12] += 0x0200; if (gTone == 0) eTone(0, 0); }      // le bleu de l'espace s'eclaircit
    return c >= 308 && gWx + (gWw >> 1) >= 630;
}
// ------------------------------------------------------------------ bilan et scores par niveau, prepares a l'avance : une ligne ou deux rangees de tuiles par image
static void gScoreLine(u16 i) {                 // 0 a 5 : niveaux ; 6 : total
    char a[24], v[12]; if (i < 6) { strcpy(a, tx(V_STAGE)); u16 n = strlen(a); a[n] = ' '; a[n + 1] = '1' + i; a[n + 2] = 0; if (i < startStage) strcpy(v, "--------"); else uintToStr(res.stage[i], v, 8); } else { strcpy(a, tx(V_TOTAL)); uintToStr(score, v, 8); }
    biText(i < 6 ? 68 + i * 16 : 180, a, v);
}
static void gPrep(u16 k) {
    if (k == 4) biCalc();
    if (k == 8 || k == 60) { memset(smL, 0, sizeof smL); memset(bullets, 0, sizeof bullets); }
    if (k >= 10 && k < 24) biItem(k - 10, 15);
    if (k >= 62 && k < 69) gScoreLine(k - 62);
    u16 p = k >= 70, r = p ? k - 70 : k - 30; if (k >= 30 && r < BI_H) { biRow(r, ePix + 1000); DMA_queueDma(DMA_VRAM, ePix + 1000, (T_GPG(p) + r * BI_W) * 32, BI_W * 16, 2); }
}
// ------------------------------------------------------------------ deroulement
static void gFinal(void) {                      // raccourci : fenetre a droite, pluie, plus de texte
    memset(gP, 0, G_NP * sizeof(Part)); memset(gX, 0, sizeof gX); gO.on = 0; gRain = 0; gCx = 0; gCy = -6; gV = 308; gNp = 0; gWw = 246; gWh = 354; gWx = 508; gDirty = 1; ePal[12] = 0x0600; gTone = 0; eTone(0, 0); joyOld = joy;
}
static void staffroll(void) {
    endScreen(FALSE); eFast = 0; memset(ePal, 0, sizeof ePal); memcpy(ePal, gen_pal, 64);
    VDP_loadTileData(gen_spr, T_GEN, N_GENSPR, DMA); for (u16 y = 0; y < 32; y++) for (u16 x = 0; x < 40; x++) VDP_setTileMapXY(BG_B, T_GEN + 1, x, y);
    memset(gP, 0, G_NP * sizeof(Part)); memset(gX, 0, sizeof gX); memset(&gO, 0, sizeof gO); memset(gGeo, 0xFF, sizeof gGeo); memset(gM, 0, 4096);
    gCx = gCy = gOff = 0; gWx = 320; gWw = 384; gWh = 320; gT = gV = gE = gNp = 0; gRain = gPage = gRows = gSkip = gOsc = 0; gDirty = 1; gTone = 8;
    for (Part* p = gP; p < gP + G_NP; p++) { p->on = 1; p->x = gRnd(384); p->y = gRnd(320); p->a = random(); p->speed = 10; vel(&p->vx, &p->vy, p->a, 10); }
    for (u16 i = 0; i < G_NE; i++) { gS[i].x = gRnd(448); gS[i].y = gRnd(384); } for (u16 i = 0; i < G_NT; i++) gTr[i].x = NUL;
    const u16* B = gen_bars; joyOld = joy; mPlay(mus_staff); lastV = vtimer; dbg[5] = 0;
    while (gT < B[0] && !gSkip) { if (gTone && gT == (9 - gTone) * 12) { gTone--; eTone(gTone, E_BLACK); } gFrame(); }
    if (!gSkip) {                               // les points se rassemblent, un disque blanc grandit : l'orbe
        for (Part* p = gP; p < gP + G_NP; p++) { p->vx = -(p->x / 32); p->vy = -(p->y / 32); } gO.on = gO.r = 1;
        for (u16 k = 1; k <= 32; k++) { if (!(k & 7)) for (Part* p = gP; p < gP + G_NP; p++) if (p->cel < 5) p->cel++; if (gO.r < 16 && (gT & 1)) gO.r++; gFrame(); }
        for (Part* p = gP; p < gP + G_NP; p++) p->on = 0; gO.r = 16; gRain = 1;
    }
    bool f, w; u16 k = 0;
    for (w = FALSE; !gSkip && !(w && gT >= B[1]);) { w = gVirage(); gFrame(); }
    for (f = FALSE, k = 0; !gSkip && !f; k++) { gVirage(); if (k > 128) gText(1, 1, B[2]); f = gText(0, 0, B[2]); gFrame(); }
    gX[1].st = 0; gDirty = 1;
    for (f = FALSE; !gSkip && !f;) { gVirage(); f = gText(0, 2, B[3]); gFrame(); }
    for (f = FALSE, k = 0; !gSkip && !f; k++) { gVirage(); if (k > 256) gText(1, 4, B[4]); f = gText(0, 3, B[4]); gFrame(); }
    while (!gSkip && gX[1].st) { gVirage(); gText(1, 4, B[4]); gFrame(); }
    if (!gSkip) { for (Part* p = gP; p < gP + G_NP; p++) gSparkle(p, 92 + (random() & 63)); gO.on = 0; gRain = 1; gV = 0; gNp = 0; }      // l'orbe eclate
    for (f = FALSE; !gSkip && !f;) { f = gChute(); gFrame(); }
    for (u16 i = 5; i < 10; i++) for (f = FALSE; !gSkip && !f;) { gChute(); f = gText(0, i, B[i]); gFrame(); }
    if (gSkip) gFinal();
    s16 dir = 0;
    for (gE = 0;; gE++) {
        u16 pr = joy & ~joyOld; gChute(); gText(0, 10, 0xFFFF); if (gE > 100) gPrep(gE - 100);
        if (gE == 256) { gRows = 17; gDirty = 1; } if (gE == 320) { gRows = BI_H; gDirty = 1; }
        if (gE == 1) VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_COLUMN);
        if (gE >= 400) {
            if (gE > 30000) gE = 29000;
            if (!dir) { if (pr & BTN_BOMB) break; if (pr & BTN_OK) { if (gOff) break; dir = 4; } if ((pr & BUTTON_DOWN) && !gOff) dir = 4; if ((pr & BUTTON_UP) && gOff) dir = -4; }
            if (dir) { gOff += dir; if (!(gOff & 7)) gDirty = 1; if (!gOff || gOff == 176) dir = 0; }
        }
        static s16 vs[20]; for (u16 i = 0; i < 20; i++) vs[i] = i < 12 ? gOff : 0; if (gE) VDP_setVerticalScrollTile(BG_A, 0, vs, 20, DMA_QUEUE);
        gFrame();
    }
    XGM2_fadeOutAndStop(90); for (u16 i = 0; i < 100; i++) { if (i % 12 == 0) eTone(min(8, i / 12 + 1), E_BLACK); gTone = 1; gChute(); gFrame(); }
    musicEnd(); VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_PLANE); VDP_setVerticalScroll(BG_A, 0); eRendre(); joyOld = joy;
}
