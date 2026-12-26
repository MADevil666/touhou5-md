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
static u16* eMap(u16 n) {                       // carte de l'image n : suites de tuiles (gen/end.py) ; deux tampons empruntes au jeu, l'image affichee et la suivante
    _Static_assert(sizeof fog >= END_W * END_H * 4, "cartes des images de fin"); static u8 w; w ^= 1; u16 *o = (u16*)fog + (w ? END_W * END_H : 0), *d = o; const u16* r = end_run + end_off[n]; const u8* l = end_len + end_off[n];
    while (d < o + END_W * END_H) { u16 v = *r++, k = *l++; if (v & 0x8000) { v &= 0x7FFF; while (k--) *d++ = v; } else while (k--) *d++ = v++; }
    return o;
}
static void eCells(const u8* p, u8* d, u16 n) { for (n >>= 2; n; n--) { u8 v = *p++; *d++ = v & 3; v >>= 2; *d++ = v & 3; v >>= 2; *d++ = v & 3; *d++ = v >> 2; } }      // palettes des cases : 2 bits chacune
static void showPic(u16 n, u16 speed) {         // speed 0 : d'un coup ; sinon les masques du fondu d'origine, une image de plus par point de speed
    static const u32 mask[5][4] = {{0, 0x0F0F0F0F, 0, 0x0000F0F0}, {0xF000F000, 0x000F000F, 0x00F000F0, 0x0F000F00}, {0xF0F0F0F0, 0x0F0F0F0F, 0xF0F0F0F0, 0x0F0F0F0F}, {0xFFF0FFF0, 0x0FFF0FFF, 0xF0FFF0FF, 0xFF0FFF0F}, {~0, ~0, ~0, ~0}};
    if (lang == JP) n = end_jp[n];               // texte dessine : images japonaises d'origine
    const u16* to = eMap(n); const u8* ce = end_cell + mulu(n, END_W * END_H / 4); static const u8* cc; static u8 c0[END_W * 4], c1[END_W * 4]; static u16 att[4][END_W];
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
// Textes : comme dans TH05, une page entiere se prepare hors de l'ecran, puis remplace la precedente en quatre trames. La fenetre est une image de 40x6 tuiles ;
// deux pages a un bit par pixel (affichee, suivante), une couleur par ligne de pixels. Tampons empruntes au jeu.
#define T_TXT  T_GLYPH
#define ET_LEN (END_W * 48)
#define etO    ((u8*)bullets)
#define etN    (etO + ET_LEN)
#define etF    ((u8*)young)                     // police latine et symboles, un bit par pixel
_Static_assert(sizeof bullets >= ET_LEN * 2 && sizeof young >= (FONT_LEN + N_GLYPHS) * 8, "tampons des textes de fin");
static u8 etCO[48], etCN[48], etPend, etY;      // couleurs ; page en attente ; ligne de pixels de la derniere ligne de texte
static __attribute__((optimize("O3"), noinline)) void etBand(u16 k, const u32* mk) {      // moitie k de la fenetre, melange des deux pages selon la trame
    u32* d = ePix; const u8 *o = etO + k * END_W * 24, *n = etN + k * END_W * 24;
    for (u16 r = k * 3; r < k * 3 + 3; r++) {
        u32 co[8], cn[8]; for (u16 y = 0; y < 8; y++) { co[y] = 0x11111111UL * etCO[r * 8 + y] & ~mk[y & 3]; cn[y] = 0x11111111UL * etCN[r * 8 + y] & mk[y & 3]; }
        for (u16 x = END_W; x; x--, o += 8, n += 8) {
            if (!(((u32*)o)[0] | ((u32*)o)[1] | ((u32*)n)[0] | ((u32*)n)[1])) { for (u16 y = 8; y; y--) *d++ = 0; continue; }
            for (u16 y = 0; y < 8; y++) *d++ = (jBits(o[y]) & co[y]) | (jBits(n[y]) & cn[y]);
        }
    }
    DMA_queueDma(DMA_VRAM, ePix, (T_TXT + k * END_W * 3) * 32, END_W * 48, 2); endFrame();
}
static void etShow(u16 speed) {                 // box_1_to_0_animate() : speed images par trame
    static const u32 M[5][4] = {{0xF000F000, 0, 0x00F000F0, 0}, {0xF000F000, 0x0F000F00, 0x00F000F0, 0x000F000F}, {0xF0F0F0F0, 0x0F000F00, 0xF0F0F0F0, 0x000F000F}, {0xF0F0F0F0, 0x0F000F00, 0xF0F0F0F0, 0x0F0F0F0F}, {~0, ~0, ~0, ~0}};
    for (u16 i = eFast ? 4 : 0; i < 5; i++) { etBand(0, M[i]); etBand(1, M[i]); if (i < 4 && speed > 2) eWait(speed - 2); }
    memcpy(etO, etN, ET_LEN); memcpy(etCO, etCN, sizeof etCO); etPend = 0;
}
static void etClear(void) { memset(etO, 0, ET_LEN * 2); memset(etCO, 0, sizeof etCO); memset(etCN, 0, sizeof etCN); etPend = 0; static const u32 z[4] = {0, 0, 0, 0}; etBand(0, z); etBand(1, z); }
static void etOpen(void) {
    TileSet* ts = fontGet(); for (u16 i = 0; i < (FONT_LEN + N_GLYPHS) * 8; i++) { u32 v = i < FONT_LEN * 8 ? ts->tiles[i] : end_glyphs[i - FONT_LEN * 8]; u8 b = 0; for (u16 k = 0; k < 8; k++, v <<= 4) b = b << 1 | (v >> 28 > 1); etF[i] = b; } MEM_free(ts);
    for (u16 i = 0; i < END_W * 6; i++) VDP_setTileMapXY(WINDOW, TA(3, 0x8000 | (T_TXT + i)), i % END_W, END_H + i / END_W);
    etClear();
}
static void etPut(const u8* q, u16 h, u16 x, u16 y) { u8* d = etN + (((y >> 3) * END_W + x) << 3); y &= 7; while (h--) { d[y] |= *q++; if (++y == 8) { y = 0; d += END_W * 8; } } }
static void etLine(const EndOp* e, u16 row) {
    u16 h = lang == JP ? 12 : 8, y = lang == JP ? row * 12 : (row + 1) << 3, x = 1; if (y + h > 48) return; etY = y; memset(etCN + y, 15 - e->a, h); etPend = 1;
    for (const char* s = e->s; *s && x < END_W - 1; x++) if (lang == JP) { etPut(jp12[J_CODE(s)], 12, x, y); s += 2; } else { u16 c = (u8)*s++; etPut(etF + ((c < 32 ? FONT_LEN + c - 1 : c - 32) << 3), 8, x, y); }
}
static void etKey(u16 cel) {                    // touche Retour, a droite de la derniere ligne : quatre dessins ; 4 = efface
    u32 t[16]; memset(t, 0, sizeof t); if (cel < 4) { const u32* g = end_glyphs + (N_GLYPHS - 4 + cel) * 8; for (u16 y = 0; y < 8; y++) t[(etY & 7) + y] = g[y] & 0xEEEEEEEE ? (g[y] & 0xEEEEEEEE) | ((g[y] >> 1) & 0x11111111) : 0; }
    static u32 b[16]; memcpy(b, t, sizeof b); u16 r = etY >> 3; DMA_queueDma(DMA_VRAM, b, (T_TXT + r * END_W + END_W - 1) * 32, 16, 2); if (r < 5) DMA_queueDma(DMA_VRAM, b + 8, (T_TXT + r * END_W + END_W * 2 - 1) * 32, 16, 2);
}
static void eRendre(void) { memset(fog, 0, sizeof fog); memset(bullets, 0, sizeof bullets); memset(young, 0, sizeof young); }      // tampons du jeu
static void ending(void) {
    static const u8* const mus[3] = {mus_ed01, mus_ed02, mus_ed00}; const EndOp* script = (lang ? lang_end[lang - 1] : endings)[chr + (startStage == EXTRA ? 8 : contN ? 4 : 0)];      // un seul continue suffit pour la mauvaise fin
    XGM2_stop(); eCur = NULL; eFast = 0; endScreen(TRUE); joyOld = joy;
    for (u16 i = 0; i < END_W * END_H; i++) VDP_setTileMapXY(BG_B, TA(0, T_PIC + i), i % END_W, i / END_W);
    vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    memcpy(ePal, end_pal, 96); ePal[0] = 0; ePal[48 + 15] = E_WHITE; ePal[48 + 14] = 0x04EE; ePal[48 + 13] = 0x0A8C; picTop = 0;      // texte blanc ; jaune pour le second personnage
    etOpen(); bool blanc = FALSE;
    lastV = vtimer;
    u16 row = 0, speed = 2, gap = 1;
    for (const EndOp* e = script; e->op != E_END; e++) {
        eFast = eHeld();
        switch (e->op) {
        case E_PIC: if (!e->a && !e->b) blanc = TRUE; else showPic(e->a, e->b); break;      // image 0 : ecran blanc, texte compris ; seule sa montee se voit
        case E_LINE:
            if (e->b) { if (etPend) etShow(speed); memset(etN, 0, ET_LEN); row = 0; const EndOp* n = e; while (n->op == E_LINE) n++; gap = n - e > 2 ? 1 : 2; if (lang == JP) row = n - e <= 2; }     // interligne double jusqu'a deux lignes
            etLine(e, row); row += lang == JP ? 1 : gap; break;
        case E_KEY:
            if (etPend) etShow(speed); if (eHeld()) break;
            for (u16 t = 0;; t++) { if (!(t & 7)) etKey((t >> 3) & 3); endFrame(); if (t > 4 && (eKey() || eHeld())) break; }
            etKey(4); endFrame(); break;
        case E_CLEAR: etClear(); row = 0; break;
        case E_MUSIC: mPlay(mus[e->a]); break;
        case E_MUSOFF: XGM2_fadeOutAndStop(120); break;
        case E_FADE:
            if (etPend && (e->a & 1)) etShow(speed);
            if (blanc) { blanc = FALSE; for (u16 k = 0; k <= 8; k++) { u16 v = k > 7 ? 7 : k; for (u16 i = 0; i < 64; i++) eBuf[i] = v * 0x0222; DMA_queueDma(DMA_CRAM, eBuf, 0, 64, 2); eWait(eFast ? 1 : 2); } eOff = 1; break; }      // du noir au blanc ; l'image suivante se prepare sans se voir (\\t200)
            eFade(e->a & 1, e->a & 2 ? E_WHITE : E_BLACK, e->b); break;
        case E_WAIT: if (etPend) etShow(speed); eWait(eFast ? 1 : e->b); break;
        case E_SPEED: speed = e->b; break;
        }
        dbg[6] = e - script;
    }
    musicEnd(); eWait(eFast ? 1 : 40); eRendre();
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
#define T_MASK 1420                             // case posee sur toute l'image, dans le plan A : noire (couleur 14), puis percee par les masques d'origine
static void castMask(u16 k) { static const u32 M[3][4] = {{0xEEEEEEEE, 0xEEEEEEEE, 0xEEEEEEEE, 0xEEEEEEEE}, {0xEEEEEEEE, 0xEEE0EEE0, 0xEEEEEEEE, 0xE0EEE0EE}, {0x0EEE0EEE, 0xEEE0EEE0, 0xEE0EEE0E, 0xE0EEE0EE}}; DMA_queueDma(DMA_VRAM, (void*)M[k], T_MASK * 32, 8, 2); DMA_queueDma(DMA_VRAM, (void*)M[k], T_MASK * 32 + 16, 8, 2); }
static void allcast(void) {
    jReset(T_GLYPH, 0); endScreen(FALSE); castFont(); VDP_fillTileMapRect(BG_B, TA(0, 14), 0, 0, 40, 28);      // tuile systeme 14 = couleur 14, noire dans ces images
    eCur = NULL; joyOld = joy; vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    for (u16 i = 0; i < END_W * END_H; i++) VDP_setTileMapXY(BG_B, TA(0, T_PIC + i), i % END_W, i / END_W + 3);
    mPlay(mus_cast); castT0 = lastV = vtimer; u16 m = 2, l = 0; castWait(m);
    for (u16 s = 0; s < 7; s++) {
        eFast = eHeld(); if (s) eFade(TRUE, E_BLACK, 2); else eWait(eFast ? 1 : 16);
        castMask(0); VDP_clearPlane(BG_A, TRUE); VDP_fillTileMapRect(BG_A, TA(0, 0x8000 | T_MASK), 0, 3, END_W, END_H); eCur = NULL; picTop = 3; showPic(cast_pic[chr * 7 + s], 0); ePal[16 + 15] = E_WHITE; ePal[16 + 1] = 0;
        eTone(0, E_BLACK); eOff = FALSE; for (u16 k = 1; k < 3; k++) { castMask(k); eWait(eFast ? 1 : 8); } VDP_clearPlane(BG_A, TRUE);      // allcast.cpp : deux masques seulement, 8 images chacun, puis l'image
        u16 n = cast_lines[s], y = 14 - n + (n < 12);
        for (u16 i = 0; i < n; i++, l++, y += 2) {
            m += 2; castWait(m); const char* t = lang_cast[lang][l];
            for (u16 k = 0; k < 4; k++) { u16 x = 0; for (const char* q = t; *q; x++) { char c[3] = {*q++, 0, 0}; if (c[0] & 0x80) c[1] = *q++; if (((x * 5) & 3) == k && c[0] != ' ') eText(BG_A, c, 1, x, y); } eWait(eHeld() ? 1 : 3); }
        }
        dbg[6] = s; dbg[7] = 0xD000 | (s + 1); m += 30; castWait(m);
        if (eHeld()) { castT0 = vtimer - mulu(m, CAST_BEAT) / 10; }                                     // la suite reste calee apres un defilement rapide
    }
    m += 16; castWait(m); eFast = 0; eFade(TRUE, E_BLACK, 3); eWait(2); eRendre();
}

// ------------------------------------------------------------------ generique : espace, orbe, textes cales sur les mesures de la musique
static void eSpr(s16 x, s16 y, u16 size, u16 attr) { if (spi >= 80 || x <= -24 || y <= -24 || x >= 320 || y >= 224) return; spi++; sp->y = y + 128; ((u16*)sp)[1] = (size << 8) | spi; sp->attribut = attr; sp->x = x + 128; sp++; }
// Bilan : memes statistiques, meme calcul et memes titres que TH05 (bareme et plafond selon le rang, les vies et les bombes choisies)
static u8 lost;                                 // partie perdue (ES_SCORE de TH05) : bilan apres les records
static u32 skill, slowF;                        // slowF : images perdues pendant le jeu seulement
static u32 share(u16 total, u16 part) { return total == part ? (total ? 1000000 : 0) : total ? 1000000 / total * part : 0; }
static char bilan[10][12]; static u16 biN, biA; static bool biFlou;      // dix valeurs, titre et conseil ; biFlou : trop de ralentissements pour juger
static void biPct(u16 k, u32 v) { sprintf(bilan[k], "%d.%02d", (u16)(v / 10000), (u16)(v / 100 % 100)); strcat(bilan[k], "%"); }
static char biSkill[12];
static void biCalc(void) {
    bool ex = startStage == EXTRA; const char* rn = rankName[recRank()]; u16 n = 0; while (*rn) { if (*rn != ' ') bilan[0][n++] = *rn; rn++; } bilan[0][n] = 0;
    uintToStr(score, bilan[1], 1); uintToStr(res.miss, bilan[2], 1); uintToStr(res.bombs, bilan[3], 1);
    u32 v = lost ? share(ex ? 12800 : 46000, res.std) : share(EXTRA, ex ? EXTRA : EXTRA - startStage), base = v >> 2; skill = v; biPct(4, v);
    v = share(res.gone, res.killed); skill += v; biPct(5, v);
    v = share(res.spawned, res.got); skill += v; biPct(6, v);
    v = share(res.pts, res.ptsMax); skill += v; biPct(7, v);
    s32 f = 1500 + (optSlow ? 0 : 2000) + (s32)graze * 3 + ((s16)res.miss - (s16)res.bombs) * 200; f = clamp(f, 0, 10000) * 100; skill += f; biPct(8, f);
    v = share(res.frames / 10, slowF / 10); s32 k = (s32)(skill - v); biPct(9, v);
    k = k / 12 + base; v = max(res.best, score) / 1000000; k += v >= 100 ? 500000 : v * 5000;
    s32 cap = 1000000; if (ex) { k = k * 3 / 2 + 250000; cap = 2000000; }
    else {
        static const s16 lv[6] = {50, 25, 0, 0, 0, 0}, lc[6] = {100, 50, 0, -25, -50, -75}, bv[4] = {50, 30, 20, 0}, bc[4] = {100, 50, 25, 0};      // milliers : vies puis bombes de depart
        if (rank == R_EASY) { k -= 50000; cap = 800000; } else if (rank == R_HARD) { k = k * 5 / 4 + 150000; cap = 1200000; } else if (rank == R_LUNATIC) { k = k * 3 / 2 + 300000; cap = 1400000; }
        k += (lv[optLives - 1] + bv[optBombs]) * 1000L; cap += (lc[optLives - 1] + bc[optBombs]) * 1000L;
    }
    if (optSlow) { k -= 200000; cap -= 100000; }
    k -= min(res.miss, 10) * 30000L; k -= min(res.bombs, 15) * 15000L; if (lost) k = k * 7 / 8; k = clamp(k, 0, cap); skill = k;
    biFlou = res.frames / 2 <= slowF; if (biFlou) strcpy(biSkill, "??????"); else sprintf(biSkill, "%d.%02d", (u16)(k / 10000), (u16)(k / 100 % 100));
    biN = !k ? 25 : k < 1050000 ? 24 - k / 50000 : k < 1200000 ? 3 : k < 1350000 ? 2 : k < 1500000 ? 1 : 0; biA = 26 + (lost ? (res.bombs <= res.miss * 2 ? 5 : stageN >= 4 && res.pts <= 350 ? 6 : 3) : contN ? 2 : rank == R_EASY ? 4 : score < 80000000 ? 1 : res.miss >= 6 ? 7 : res.bombs >= 15 ? 8 : 0);
}
