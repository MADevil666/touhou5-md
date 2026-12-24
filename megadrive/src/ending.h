// Fin du jeu, galerie de l'Extra et generique (inclus par main.c). Donnees : gen/end.py.
// Ecran complet 320x224 : image sur le plan B (22 rangees), texte dans la fenetre (6 rangees du bas). La zone de jeu est retablie par screenInit().
#include "end_data.h"
#define VR_HS2  0xF000                          // le plan A occupe 64x32 pendant la fin : tables deplacees
#define VR_SP2  0xF400
#define T_PIC   TILE_USER_INDEX                 // 880 tuiles, une par case : le fondu se fait dans les tuiles
#define T_GLYPH (T_PIC + END_W * END_H)
#define E_BLACK 0
#define E_WHITE 0x0EEE
static u16 ePal[64], eBuf[64]; static u8 eFast, eOff;      // eOff : ecran eteint par un fondu

static void eTone(u16 k, u16 to) {              // 0 = couleurs normales, 8 = noir ou blanc complet
    for (u16 i = 0; i < 64; i++) {
        u16 c = ePal[i], o = 0;
        for (u16 h = 1; h <= 9; h += 4) { s16 v = (c >> h) & 7, t = (to >> h) & 7; o |= (u16)(v + (((t - v) * (s16)k) >> 3)) << h; }
        eBuf[i] = k >= 8 ? to : o;
    }
    DMA_queueDma(DMA_CRAM, eBuf, 0, 64, 2);
}
static void eWait(u16 n) { while (n--) endFrame(); }
static void eFade(bool out, u16 to, u16 n) { eOff = out; for (u16 k = 0; k <= 8; k++) { eTone(out ? k : 8 - k, to); eWait(eFast ? 1 : n * 2); } }
static void musicEnd(void) { while (XGM2_isProcessingFade()) endFrame(); XGM2_stop(); eWait(2); }      // un fondu encore en cours couperait la musique suivante
static bool eHeld(void) { return joy & BTN_SLOW; }
static bool eKey(void) { return joy & ~joyOld & (BTN_OK | BTN_BOMB); }

static void endScreen(bool win) {               // ecran noir, plans 64x32
    for (u16 i = 0; i < 64; i++) ePal[i] = 0;
    eTone(8, E_BLACK); endFrame(); DMA_waitCompletion(); VDP_setHilightShadow(FALSE);
    VDP_setPlaneSize(64, 32, FALSE); VDP_setHScrollTableAddress(VR_HS2); VDP_setSpriteListAddress(VR_SP2);
    VDP_setWindowOnRight(0); VDP_setWindowOnTop(0); if (win) VDP_setWindowOnBottom(28 - END_H);
    DMA_doVRamFill(VR_A, 0x1000, 0, 1); VDP_waitDMACompletion(); DMA_doVRamFill(VR_B, 0x1800, 0, 1); VDP_waitDMACompletion();
    VDP_setAutoInc(2); VDP_setHorizontalScroll(BG_A, 0); VDP_setHorizontalScroll(BG_B, 0); VDP_setVerticalScroll(BG_A, 0); VDP_setVerticalScroll(BG_B, 0);
}
static void eText(VDPPlane pl, const char* s, u16 pal, u16 x, u16 y) { while (*s) { if (*(const u8*)s & 0x80) { VDP_setTileMapXY(pl, TA(pal, 0x8000 | jTile(s)), x++, y); s += 2; continue; } VDP_setTileMapXY(pl, TA(pal, 0x8000 | (*s < 32 ? T_GLYPH + *s - 1 : TILE_FONT_INDEX + *s - 32)), x++, y); s++; } }

static void plainFont(void) { TileSet* ts = fontGet(); VDP_loadTileData(ts->tiles, TILE_FONT_INDEX, FONT_LEN, DMA); MEM_free(ts); }      // le lettrage du HUD occupe cette place pendant le jeu
// ------------------------------------------------------------------ images
static u16 picTop;                              // premiere rangee de l'image a l'ecran
static const u16* eCur;                         // image affichee
static void eCells(const u8* p, u8* d, u16 n) { for (n >>= 2; n; n--) { u8 v = *p++; *d++ = v & 3; v >>= 2; *d++ = v & 3; v >>= 2; *d++ = v & 3; *d++ = v >> 2; } }      // palettes des cases : 2 bits chacune
static void showPic(u16 n, u16 speed) {         // speed 0 : d'un coup ; sinon les masques du fondu d'origine, une image de plus par point de speed
    static const u32 mask[5][4] = {{0, 0x0F0F0F0F, 0, 0x0000F0F0}, {0xF000F000, 0x000F000F, 0x00F000F0, 0x0F000F00}, {0xF0F0F0F0, 0x0F0F0F0F, 0xF0F0F0F0, 0x0F0F0F0F}, {0xFFF0FFF0, 0x0FFF0FFF, 0xF0FFF0FF, 0xFF0FFF0F}, {~0, ~0, ~0, ~0}};
    if (lang == JP) n = end_jp[n];               // texte dessine : images japonaises d'origine
    const u16* to = end_maps + mulu(n, END_W * END_H); const u8* ce = end_cell + mulu(n, END_W * END_H / 4); static const u8* cc; static u8 c0[END_W * 4], c1[END_W * 4]; static u16 att[4][END_W];
    if (eCur == NULL) cc = ce;                    // fins : trois palettes par sequence (END_SETS sequences) ; galerie : une palette par image
    static u8 cp; bool neuf = eCur && !eOff && end_picpal[n] != cp; cp = end_picpal[n];
    const u16* pal = end_pal + end_picpal[n] * 16; for (u16 i = 0; i < (end_picpal[n] >= END_SETS * 3 ? 16 : 48); i++) ePal[i] = pal[i]; ePal[0] = 0;
    if (neuf && end_picpal[n] < END_SETS * 3) eTone(0, 0);      // seulement depuis le blanc uni, le meme dans toutes les palettes (verifie par gen/end.py)
    for (u16 pass = speed && eCur && !eFast ? 0 : 4; pass < 5; pass++) {
        const u32* mk = mask[pass]; u16 used = 0;
        for (u16 r = 0; r < END_H; r += 4) {
            u32* d = ePix; u16 rows = min(4, END_H - r), i = r * END_W, end = i + rows * END_W;
            eCells(cc + (i >> 2), c0, end - i); eCells(ce + (i >> 2), c1, end - i); const u8 *a0 = c0, *a1 = c1;
            u16 j = eCur ? i : end; while (j < end && eCur[j] == to[j] && c0[j - i] == c1[j - i]) j++;
            if (eCur && j == end) continue;          // bande identique
            u16* q = att[0]; bool late = pass >= 2;       // une case qui change de palette bascule au milieu du fondu
            for (; i < end; i++) {
                u8 k0 = *a0++, k1 = *a1++; *q++ = TA(late ? k1 : k0, T_PIC + i);
                if (k0 != k1 && pass < 4) { const u32* b = end_tiles + ((u32)(late ? to[i] : eCur[i]) << 3); for (u16 y = 0; y < 8; y++) *d++ = *b++; continue; }
                const u32* b = end_tiles + ((u32)to[i] << 3);
                if (pass == 4 || eCur[i] == to[i]) { *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; }
                else { const u32* a = end_tiles + ((u32)eCur[i] << 3); for (u16 y = 0; y < 8; y++) { u32 o = *a++; *d++ = o ^ ((o ^ *b++) & mk[y & 3]); } }
            }
            DMA_queueDma(DMA_VRAM, ePix, (T_PIC + r * END_W) * 32, rows * END_W * 16, 2); if (pass == 2 || pass == 4) for (u16 k = 0; k < rows; k++) DMA_queueDma(DMA_VRAM, att[k], VR_B + (r + picTop + k) * 128, END_W, 2);
            endFrame(); used++;
        }
        if (pass < 4 && speed > used) eWait(speed - used);
    }
    eCur = to; cc = ce;
}

// ------------------------------------------------------------------ scenes de fin (scripts _ED10 a _ED13)
static void jeClear(void);
static void clearText(void) { if (lang == JP) { jeClear(); return; } VDP_fillTileMapRect(WINDOW, TA(1, 0x8000 | 1), 0, END_H, END_W, 28 - END_H); }
#define T_FONT2(c) (T_GLYPH + N_GLYPHS + (c) * (FONT_LEN + N_GLYPHS))
static void cText(char ch, u16 col, u16 x, u16 y) { u16 c = (u8)ch; VDP_setTileMapXY(WINDOW, TA(3, 0x8000 | (!col ? (c < 32 ? T_GLYPH + c - 1 : TILE_FONT_INDEX + c - 32) : T_FONT2(col - 1) + (c < 32 ? FONT_LEN + c - 1 : c - 32))), x, y); }
// Japonais : la fenetre entiere est une image de 40x6 tuiles rangees par colonnes de trois ; quatre lignes de 12 points
#define T_JE T_GLYPH
static void jeRow(u16 k) { jDraw(ePix, k, 0, END_W, 0); DMA_queueDma(DMA_VRAM, ePix, (T_JE + k * END_W * 3) * 32, END_W * 48, 2); endFrame(); }
static void jeClear(void) { memset(jc, 0, sizeof jc); jeRow(0); jeRow(1); }
static void jeOpen(void) { for (u16 k = 0, t = T_JE; k < 2; k++) for (u16 x = 0; x < END_W; x++) for (u16 y = 0; y < 3; y++) VDP_setTileMapXY(WINDOW, TA(3, 0x8000 | t++), x, END_H + k * 3 + y); jeClear(); }
static void jeCol(u16 line, u16 x) { static u32 b[24]; u16 k = line >> 1; jDraw(b, k, x, 1, 0); DMA_queueDma(DMA_VRAM, b, (T_JE + (k * END_W + x) * 3) * 32, 48, 2); }
static void jeKey(bool on) { jc[3][39] = on ? 6 : 0; jCol[3] = 15; jeCol(3, 39); }
static void jeLine(const EndOp* e, u16 line, u16 speed) {
    static u16 full[40]; line &= 3; jCol[line] = 15 - e->a; memset(jc[line], 0, sizeof jc[0]); u16 n = jSet(e->s, line, 1); memcpy(full, jc[line], sizeof full); memset(jc[line], 0, sizeof jc[0]);
    for (u16 x = 1; x <= n && !eFast; x++) {
        jc[line][x] = full[x]; if (full[x] < 2) continue;
        jeCol(line, x); for (u16 t = max(speed >> 1, 1); t; t--) { endFrame(); if (eKey() || eHeld()) { eFast = 1; break; } }
    }
    if (eFast) { memcpy(jc[line], full, sizeof full); jeRow(line >> 1); }
}
static void ending(void) {
    static const u8* const mus[3] = {mus_ed01, mus_ed02, mus_ed00}; const EndOp* script = (lang ? lang_end[lang - 1] : endings)[chr + (startStage == EXTRA ? 8 : contN ? 4 : 0)];      // un seul continue suffit pour la mauvaise fin
    XGM2_stop(); eCur = NULL; eFast = 0; endScreen(TRUE); joyOld = joy;
    for (u16 i = 0; i < END_W * END_H; i++) VDP_setTileMapXY(BG_B, TA(0, T_PIC + i), i % END_W, i / END_W);
    plainFont(); VDP_loadTileData(end_glyphs, T_GLYPH, N_GLYPHS, DMA); clearText(); vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    memcpy(ePal, end_pal, 96); ePal[0] = 0; ePal[48 + 15] = E_WHITE; ePal[48 + 14] = 0x04EE; ePal[48 + 13] = 0x0A8C; picTop = 0;      // texte blanc ; jaune pour le second personnage
    if (lang == JP) jeOpen(); else {
    TileSet* ts = fontGet(); static const u32 M[2] = {0xEEEEEEEE, 0xDDDDDDDD};      // memes caracteres en couleurs 14 et 13 : une seule palette pour le texte
    for (u16 c = 0; c < 2; c++) {
        for (u16 i = 0; i < (FONT_LEN + N_GLYPHS) * 8; i++) ePix[i % 1280] = (i < FONT_LEN * 8 ? ts->tiles[i] : end_glyphs[i - FONT_LEN * 8]) & M[c];
        DMA_doDma(DMA_VRAM, ePix, T_FONT2(c) * 32, (FONT_LEN + N_GLYPHS) * 16, 2);
    }
    MEM_free(ts); }
    lastV = vtimer;
    u16 row = 0, speed = 2, gap = 1;
    for (const EndOp* e = script; e->op != E_END; e++) {
        eFast = eHeld();
        switch (e->op) {
        case E_PIC: showPic(e->a, e->b); break;
        case E_LINE: {
            if (e->b) { clearText(); row = 0; const EndOp* n = e; while (n->op == E_LINE) n++; gap = n - e > 2 ? 1 : 2; if (lang == JP) row = n - e <= 2; }     // interligne double jusqu'a deux lignes
            if (lang == JP) { jeLine(e, row++, speed); break; }
            u16 x = 1, t = 0; const char* s = e->s;
            for (; *s; s++) {
                cText(*s, e->a, x++, END_H + 1 + row);
                if (eFast || *s == ' ') continue;
                for (t = speed >> 1; t; t--) { endFrame(); if (eKey() || eHeld()) { eFast = 1; break; } }
            }
            row += gap; break; }
        case E_KEY: {
            if (lang == JP) { for (u16 t = 0;; t++) { if (!(t & 15)) jeKey(t & 16); endFrame(); if (t > 4 && (eKey() || eHeld())) break; } jeKey(FALSE); endFrame(); break; }
            for (u16 t = 0;; t++) { cText((t & 16) ? 5 : ' ', 0, 38, 26); endFrame(); if (t > 4 && (eKey() || eHeld())) break; }
            cText(' ', 0, 38, 26); break; }
        case E_CLEAR: clearText(); row = 0; break;
        case E_MUSIC: mPlay(mus[e->a]); break;
        case E_MUSOFF: XGM2_fadeOutAndStop(120); break;
        case E_FADE: eFade(e->a & 1, e->a & 2 ? E_WHITE : E_BLACK, e->b); break;
        case E_WAIT: eWait(eFast ? 1 : e->b); break;
        case E_SPEED: speed = e->b; break;
        }
        dbg[6] = e - script;
    }
    musicEnd(); eWait(eFast ? 1 : 40);
}

// ------------------------------------------------------------------ galerie de l'Extra : 7 images, 47 lignes, une toutes les 2 mesures puis 30 mesures d'attente (B : defilement rapide)
#define CAST_BEAT 249                           // dixiemes d'image par mesure de la partition
static u32 castT0;
static bool castWait(u16 m) { while ((vtimer - castT0) * 10 < mulu(m, CAST_BEAT)) { endFrame(); if (eHeld()) return TRUE; } return FALSE; }
static void castFont(void) {                    // police sans fond, avec une ombre
    TileSet* ts = fontGet(); u8* p = (u8*)ts->tiles; static u8 g[8][8];
    for (u16 i = 0; i < FONT_LEN; i++, p += 32) {
        for (u16 y = 0; y < 8; y++) for (u16 x = 0; x < 8; x++) { u8 c = p[y * 4 + (x >> 1)]; g[y][x] = (x & 1 ? c & 15 : c >> 4) != 0; }
        for (u16 y = 0; y < 8; y++) for (u16 x = 0; x < 8; x++) {
            u8 v = g[y][x] ? 15 : (x && g[y][x - 1]) || (y && g[y - 1][x]) || (x && y && g[y - 1][x - 1]) || (x < 7 && g[y][x + 1]) || (y < 7 && g[y + 1][x]) ? 1 : 0;
            u8* q = &p[y * 4 + (x >> 1)]; *q = x & 1 ? (*q & 0xF0) | v : (*q & 0x0F) | (v << 4);
        }
    }
    VDP_loadTileData(ts->tiles, TILE_FONT_INDEX, FONT_LEN, DMA); MEM_free(ts);
}
static void allcast(void) {
    jReset(T_GLYPH, 0); endScreen(FALSE); castFont(); VDP_fillTileMapRect(BG_B, TA(0, 14), 0, 0, 40, 28);      // tuile systeme 14 = couleur 14, noire dans ces images eCur = NULL; joyOld = joy; vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    for (u16 i = 0; i < END_W * END_H; i++) VDP_setTileMapXY(BG_B, TA(0, T_PIC + i), i % END_W, i / END_W + 3);
    mPlay(mus_cast); castT0 = lastV = vtimer; u16 m = 2, l = 0; castWait(m);
    for (u16 s = 0; s < 7; s++) {
        eFast = eHeld(); if (s) eFade(TRUE, E_BLACK, 1);
        VDP_clearPlane(BG_A, TRUE); eCur = NULL; picTop = 3; showPic(cast_pic[chr * 7 + s], 0); ePal[16 + 15] = E_WHITE; ePal[16 + 1] = 0; eFade(FALSE, E_BLACK, 2);
        u16 n = cast_lines[s], y = 14 - n + (n < 12);
        for (u16 i = 0; i < n; i++, l++, y += 2) {
            m += 2; castWait(m); const char* t = lang_cast[lang][l];
            for (u16 k = 0; k < 4; k++) { u16 x = 0; for (const char* q = t; *q; x++) { char c[3] = {*q++, 0, 0}; if (c[0] & 0x80) c[1] = *q++; if (((x * 5) & 3) == k && c[0] != ' ') eText(BG_A, c, 1, x, y); } eWait(eHeld() ? 1 : 3); }
        }
        dbg[6] = s; dbg[7] = 0xD000 | (s + 1); m += 30; castWait(m);
        if (eHeld()) { castT0 = vtimer - mulu(m, CAST_BEAT) / 10; }                                     // la suite reste calee apres un defilement rapide
    }
    m += 16; castWait(m); eFast = 0; eFade(TRUE, E_BLACK, 3); eWait(2);
}

// ------------------------------------------------------------------ generique : espace, orbe, textes cales sur les mesures de la musique
#define N_PART 36
#define N_ST   30
#define T_STAFF TILE_USER_INDEX
#define T_ORB  (T_STAFF + N_STAFF)
#define T_PART (T_ORB + 36)
typedef struct { s16 x, y, vx, vy, speed; u8 a, cel, on, dir; } Part;      // unites PC-98 (1/16 pixel) autour du centre de l'espace
static Part pt[N_PART]; static struct { s16 x, y; } es[N_ST];
static s16 camY, orbX, orbY, orbVy; static u8 orbOn, partMode;             // partMode : 0 derive, 1 rassemblement, 2 etincelles, 3 chute
static struct { u16 t0, t1; u8 id, x, y, last; } sText[2];                 // deux textes au plus a l'ecran
static u16 sRow[2][8][40];
static void eSpr(s16 x, s16 y, u16 size, u16 attr) { if (spi >= 80 || x <= -24 || y <= -24 || x >= 320 || y >= 224) return; spi++; sp->y = y + 128; ((u16*)sp)[1] = (size << 8) | spi; sp->attribut = attr; sp->x = x + 128; sp++; }
static void staffMove(u16 T) {
    for (Part* p = pt; p < pt + N_PART; p++) if (p->on) {
        p->x += p->vx; p->y += p->vy - camY;
        if (partMode == 0) { if (p->x < -SP(320)) p->x += SP(640); else if (p->x > SP(320)) p->x -= SP(640); if (p->y < -SP(224)) p->y += SP(448); else if (p->y > SP(224)) p->y -= SP(448); }
        else if (partMode == 1) { if (!(T & 7) && p->cel < 5) p->cel++; }
        else if (partMode == 2) { if (!--p->speed) { p->on = 0; continue; } if (p->speed <= 35) { if (p->speed % 7 == 0 && p->cel < 5) p->cel++; } vel(&p->vx, &p->vy, p->a, p->speed); }
        else {                                  // chute en se balancant
            if (!(T & 7)) { if (!p->dir) { if (++p->a >= 0x60) p->dir = 1; } else if (--p->a <= 0x20) p->dir = 0; vel(&p->vx, &p->vy, p->a, p->speed); }
            if (p->y > SP(232)) p->on = 0;
        }
    }
    for (u16 i = 0; i < N_ST; i++) { s16 v = i & 1 ? camY >> 1 : camY; es[i].y -= v; if (es[i].y < -SP(224)) { es[i].y += SP(448); es[i].x = (random() % 640 - 320) * 16; } else if (es[i].y > SP(224)) { es[i].y -= SP(448); es[i].x = (random() % 640 - 320) * 16; } }
}
static void staffDraw(u16 T) {
    sp = vdpSpriteCache; spi = 0;
    if (orbOn) eSpr(160 + (orbX >> 5) - 12, 112 + (orbY >> 5) - 12, SZ(3, 3), TA(0, T_ORB + ((T >> 2) & 3) * 9));
    for (Part* p = pt; p < pt + N_PART; p++) if (p->on) eSpr(160 + (p->x >> 5) - 4, 112 + (p->y >> 5) - 4, 0, TA(0, T_PART + p->cel));
    for (u16 i = 0; i < N_ST; i++) eSpr(160 + (es[i].x >> 5), 112 + (es[i].y >> 5), 0, TA(0, T_PART + 6 + (i & 1)));
    dbg[2] = spi;
    if (!spi) { vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; spi = 1; } else ((u16*)&vdpSpriteCache[spi - 1])[1] &= 0xFF00;
    DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, spi * 4, 2);
}
static void staffText(u16 k, u16 T) {           // le texte apparait puis disparait de gauche a droite, bord degrade par les palettes
    u8 id = sText[k].id; if (id == 0xFF || T < sText[k].t0) return;
    const StaffText* s = &staff_text[id]; bool hide = T >= sText[k].t1; u16 e = (T - (hide ? sText[k].t1 : sText[k].t0)) >> 1;
    if (e > s->w + 6) { if (hide) sText[k].id = 0xFF; return; }
    if (((T ^ k) & 1) || e == sText[k].last) return;
    sText[k].last = e;
    for (u16 y = 0; y < s->h; y++) {
        const s16* m = staff_map + s->map + y * s->w; u16* d = sRow[k][y];
        for (u16 x = 0; x < s->w; x++) {
            s16 v = e - x; u16 q = v <= 0 ? 0 : v <= 2 ? 1 : v <= 4 ? 2 : 3; if (hide) q = 3 - q;
            d[x] = q && m[x] >= 0 ? TA(q, 0x8000 | (T_STAFF + m[x])) : 0;
        }
        DMA_queueDma(DMA_VRAM, d, VR_A + ((sText[k].y + y) * 64 + sText[k].x) * 2, s->w, 2);
    }
}
static void staffPut(u16 k, u8 id, u16 row, u16 t0, u16 t1) { sText[k].id = id; sText[k].x = (END_W - staff_text[id].w) >> 1; sText[k].y = row; sText[k].t0 = t0; sText[k].t1 = t1; sText[k].last = 0xFF; }

// Bilan : memes statistiques, meme calcul et memes titres que TH05 (bareme et plafond selon le rang, les vies et les bombes choisies)
static u8 lost;                                 // partie perdue (ES_SCORE de TH05) : bilan apres les records
static u32 skill, slowF;                        // slowF : images perdues pendant le jeu seulement
static u32 share(u16 total, u16 part) { return total == part ? (total ? 1000000 : 0) : total ? 1000000 / total * part : 0; }
static void frac(u32 v, const char* unit, u16 y) { char s[20]; sprintf(s, "%3d.%02d%s", (u16)(v / 10000), (u16)(v / 100 % 100), unit); eText(BG_A, s, 3, 22, y); }
static void verdictLabel(const char* s, u16 y) { eText(BG_A, s, 2, 7, y); }
static void verdictNum(u32 v, u16 n, u16 x, u16 y) { char s[12]; uintToStr(v, s, n); eText(BG_A, s, 3, x, y); }
static void eMid(const char* s, u16 y) { eText(BG_A, s, 3, (END_W - tlen(s)) >> 1, y); }
static void verdict(void) {
    jReset(T_ORB + N_STAFFSPR, 0); plainFont();
    eMid(tx(V_TITLE), 3); for (u16 i = 0; i < 10; i++) verdictLabel(tx(V_L0 + i), 6 + i);
    bool ex = startStage == EXTRA; eText(BG_A, rankName[recRank()], 3, 22, 6); verdictNum(score, 8, 21, 7); verdictNum(res.miss, 3, 26, 8); verdictNum(res.bombs, 3, 26, 9);
    u32 v = lost ? share(ex ? 12800 : 46000, res.std) : share(EXTRA, ex ? EXTRA : EXTRA - startStage), base = v >> 2; skill = v; frac(v, "%", 10);
    v = share(res.gone, res.killed); skill += v; frac(v, "%", 11);
    v = share(res.spawned, res.got); skill += v; frac(v, "%", 12);
    v = share(res.pts, res.ptsMax); skill += v; frac(v, "%", 13);
    s32 f = 1500 + (optSlow ? 0 : 2000) + (s32)graze * 3 + ((s16)res.miss - (s16)res.bombs) * 200; f = clamp(f, 0, 10000) * 100; skill += f; frac(f, "%", 14);
    v = share(res.frames / 10, slowF / 10); s32 k = (s32)(skill - v); frac(v, "%", 15);
    k = k / 12 + base; v = max(res.best, score) / 1000000; k += v >= 100 ? 500000 : v * 5000;
    s32 cap = 1000000; if (ex) { k = k * 3 / 2 + 250000; cap = 2000000; }
    else {
        static const s16 lv[6] = {50, 25, 0, 0, 0, 0}, lc[6] = {100, 50, 0, -25, -50, -75}, bv[4] = {50, 30, 20, 0}, bc[4] = {100, 50, 25, 0};      // milliers : vies puis bombes de depart
        if (rank == R_EASY) { k -= 50000; cap = 800000; } else if (rank == R_HARD) { k = k * 5 / 4 + 150000; cap = 1200000; } else if (rank == R_LUNATIC) { k = k * 3 / 2 + 300000; cap = 1400000; }
        k += (lv[optLives - 1] + bv[optBombs]) * 1000L; cap += (lc[optLives - 1] + bc[optBombs]) * 1000L;
    }
    if (optSlow) { k -= 200000; cap -= 100000; }
    k -= min(res.miss, 10) * 30000L; k -= min(res.bombs, 15) * 15000L; if (lost) k = k * 7 / 8; k = clamp(k, 0, cap); skill = k;
    verdictLabel(tx(V_SKILL), 18);
    if (res.frames / 2 <= slowF) { eText(BG_A, "??????", 3, 22, 18); eMid(tx(V_UNDEF), 20); return; }
    frac(k, "", 18);
    u16 n = !k ? 25 : k < 1050000 ? 24 - k / 50000 : k < 1200000 ? 3 : k < 1350000 ? 2 : k < 1500000 ? 1 : 0, a = 26 + (lost ? (res.bombs <= res.miss * 2 ? 5 : stageN >= 4 && res.pts <= 350 ? 6 : 3) : contN ? 2 : rank == R_EASY ? 4 : score < 80000000 ? 1 : res.miss >= 6 ? 7 : res.bombs >= 15 ? 8 : 0);
    eMid(tx(U_0 + n), 20); eMid(tx(U_0 + a), 22);
}
static void stageScores(void) {
    eMid(tx(V_SCORE), 3);
    if (startStage == EXTRA) { verdictLabel(tx(V_EXTRA), 7); verdictNum(res.stage[EXTRA], 8, 21, 7); }
    else for (u16 i = 0; i < EXTRA; i++) { char s[2] = {'1' + i, 0}; verdictLabel(tx(V_STAGE), 7 + i * 2); eText(BG_A, s, 2, 8 + tlen(tx(V_STAGE)), 7 + i * 2); if (i < startStage) eText(BG_A, "--------", 3, 21, 7 + i * 2); else verdictNum(res.stage[i], 8, 21, 7 + i * 2); }
    verdictLabel(tx(V_TOTAL), 20); verdictNum(score, 8, 21, 20);
}
static void clearA(u16 rows) { for (u16 y = 0; y < rows; y++) { VDP_clearTileMapRect(BG_A, 0, y, END_W, 1); if ((y & 7) == 7) endFrame(); } }

static void staffroll(bool only) {              // only : seulement le bilan (Extra), la musique de la galerie continue
    endScreen(FALSE); eFast = 0;
    VDP_loadTileData(staff_tiles, T_STAFF, N_STAFF, DMA); VDP_loadTileData(staff_spr, T_ORB, N_STAFFSPR, DMA);
    memcpy(ePal, staff_pal, 32); ePal[0] = 0x0200;
    for (u16 i = 0; i < 7; i++) { u16 g = (i + 1) * 0x0222; ePal[48 + 2 + i] = g; ePal[32 + 2 + i] = ((i + 2) >> 1) * 0x0222 | 0x0200; ePal[16 + 2 + i] = ((i + 1) >> 2) * 0x0222 | 0x0200; }
    ePal[48 + 15] = E_WHITE; ePal[32 + 15] = 0x0EC8; ePal[48 + 1] = ePal[32 + 1] = 0x0200;
    memset(pt, 0, sizeof pt); partMode = 0; orbOn = 0; camY = 0; orbX = orbY = orbVy = 0; sText[0].id = sText[1].id = 0xFF;
    for (Part* p = pt; p < pt + N_PART; p++) { p->on = 1; p->x = (random() % 640 - 320) * 16; p->y = (random() % 448 - 224) * 16; p->a = random(); p->speed = 8 + (random() & 15); vel(&p->vx, &p->vy, p->a, p->speed); }
    for (u16 i = 0; i < N_ST; i++) { es[i].x = (random() % 640 - 320) * 16; es[i].y = (random() % 448 - 224) * 16; }
    const u16* B = staff_bars; u16 burst = B[4] + 70, scene = 0, np = 0, hold = 0; joyOld = joy;
    if (!only) mPlay(mus_staff); lastV = vtimer; dbg[5] = 0;
    for (u16 T = 0;; T++) {
        if (T <= 128 && !(T & 15)) eTone(8 - (T >> 4), E_BLACK);
        if (T == B[0] && !only) { partMode = 1; for (Part* p = pt; p < pt + N_PART; p++) { p->vx = -(p->x / 32); p->vy = -(p->y / 32); p->cel = 0; } }     // les particules forment l'orbe
        if (T == B[0] + 32 && !only) { partMode = 2; for (Part* p = pt; p < pt + N_PART; p++) p->on = 0; orbOn = 1; }
        if (orbOn) {
            u16 c = T - B[0] - 32;
            if (c >= 80) { if (c < 176) camY++; else if (c < 344) camY += T & 1; }
            if (T & 1) {
                if (orbVy < 180) orbVy++;
                Part* p = &pt[np]; if (++np == N_PART) np = 0;
                p->on = 1; p->cel = 0; p->a = random() & 127; p->speed = 48; vel(&p->x, &p->y, p->a, 192); p->x += orbX; p->y += orbY; vel(&p->vx, &p->vy, p->a, p->speed);
            }
            orbY += orbVy - camY;
        }
        if (T == B[1]) { staffPut(0, 0, 10, T, B[2]); staffPut(1, 1, 16, T + 128, B[2]); }
        if (T == B[2] + 80) staffPut(0, 2, 12, T, B[3]);
        if (T == B[3] + 60) { staffPut(0, 3, 9, T, B[4]); staffPut(1, 4, 13, T + 150, B[4]); }
        if (T == burst) {                       // l'orbe eclate, la chute s'inverse
            orbOn = 0; for (Part* p = pt; p < pt + N_PART; p++) { p->on = 1; p->cel = 0; p->a = random() & 127; p->speed = 92 + (random() & 63); vel(&p->x, &p->y, p->a, 192); p->x += orbX; p->y += orbY; vel(&p->vx, &p->vy, p->a, p->speed); }
        }
        if (T > burst) {
            u16 c = T - burst; if (c >= 32 && camY > -6) { if (c < 128) camY--; else camY -= T & 1; }
            if (c == 308) { partMode = 3; memset(pt, 0, sizeof pt); }
            if (partMode == 3 && !(T & 7)) for (Part* p = pt; p < pt + N_PART; p++) if (!p->on) { p->on = 1; p->cel = random() % 3; p->a = 0x20 + (random() & 63); p->dir = random() & 1; p->speed = 20 + (random() & 31); p->x = (random() % 640 - 320) * 16; p->y = -SP(228); vel(&p->vx, &p->vy, p->a, p->speed); break; }
            if (c == 100 || c == 200) { ePal[0] += 0x0200; ePal[33] = ePal[49] = ePal[0]; eTone(0, 0); }
        }
        if (T == burst + 420) staffPut(0, 5, 12, T, B[5]);
        for (u16 i = 6; i < 10; i++) if (T == B[i - 1] + 80) staffPut(0, i, i == 8 ? 10 : 11, T, B[i]);
        if (!scene && T < B[9] && ((only && T > 130) || (joy & ~joyOld & BUTTON_START))) {        // raccourci : droit au bilan
            if (orbOn || T < burst) { orbOn = 0; memset(pt, 0, sizeof pt); }
            partMode = 3; camY = -6; burst = 0; T = B[9]; sText[0].id = sText[1].id = 0xFF; ePal[0] = ePal[33] = ePal[49] = 0x0600; eTone(0, 0); clearA(28); joyOld = joy;
        }
        if (!scene && T >= B[9] + 60) { scene = 1; hold = lost ? 60 : 0; staffPut(0, 10, 25, T + 1, 0xFFFF); }
        if (scene) {
            hold++; if (scene == 1 && hold == 100) { verdict(); scene = 2; }
            else if (scene >= 2 && hold > 130 && (joy & ~joyOld & (BTN_OK | BTN_BOMB))) { if (scene == 3 || lost) break; clearA(24); stageScores(); scene = 3; hold = 100; }
        }
        if (T == 0xFFF0) T = 0xFFE0;
        staffMove(T); staffText(0, T); staffText(1, T); staffDraw(T); dbg[4] = T; dbg[7] = 0xE000 | scene; endFrame();
    }
    XGM2_fadeOutAndStop(90); eFade(TRUE, E_BLACK, 4); musicEnd(); joyOld = joy;
}
