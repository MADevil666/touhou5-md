// Texte sans fond dans le plan A, fondu entre les niveaux, titres du niveau et des musiques (overlay.cpp de TH04/TH05). Inclus par main.c.
#include "overlay_data.h"
// ------------------------------------------------------------------ tuiles : tous les trous de la memoire video (fin des kunais, tables de defilement et de sprites, colonnes cachees de la fenetre)
#define OV_N 131
#define SLOT_T(s) (T_DYN + 48 + (stageN == EXTRA ? 108 : 0) + (s) * 75)      // boulettes orientees ; pendant un dialogue : lettres bleues ou texte japonais
static u16 ovTile(u16 k) {
    if (k < 31) return 1601 + k; k -= 31; if (k < 12) return 1652 + k; k -= 12; if (k < 16) return 1424 + k; k -= 16;
    if (k < 56) return 1664 + (k >> 1) * 4 + (k & 1) * 3; return 1776 + k - 56;
}
static u16 fontT[FONT_LEN], ovN, ovFade, ovNote, ovJ, ovLine, ovSpark[6], ovY[64];       // fontT : case prete a poser dans le plan A, 0 = vide ; ovY : lettres jaunes de "STAGE n"
static void glyphShade(const u32* s, u32* d, u32 col) {          // pixels pleins en col, ombre portee d'un pixel en couleur 1 (noir)
    u32 up = 0; for (u16 y = 0; y < 8; y++) { u32 m = s[y]; m |= m >> 1; m |= m >> 2; m &= 0x11111111; u32 sh = ((m >> 4) | up | (up >> 4)) & ~m; d[y] = m * col | sh; up = m; }
}
static bool dans(const char* s, char c) { while (*s) if (*s++ == c) return TRUE; return FALSE; }
static u16 ovAdd(const u32* t) { u16 k = ovTile(ovN++); VDP_loadTileData(t, k, 1, CPU); return 0x8000 | k; }
static const char* ovStage(void) { static char num[8] = "STAGE 1"; num[6] = '1' + stageN; return demoN ? "DEMO PLAY" : stageN == 5 ? "FINAL STAGE" : stageN == EXTRA ? "EXTRA STAGE" : num; }
static void ovLoad(void) {                      // acces direct : apres hard()
    TileSet* ts = fontGet(); const u32* p = (const u32*)ts->tiles; u32 t[8]; ovN = 0; const Accent* a = lang_acc[lang];
    memset(fontT, 0, sizeof fontT); memset(ovY, 0, sizeof ovY);
    for (u16 c = 1; c < FONT_LEN; c++) {
        if (dans("#$%&*;<@[\\]^_`{|}", c + 32)) { const Accent* q = a; if (!q) continue; while (q->c && q->c != c) q++; if (!q->c) continue; }      // signes inutilises, sauf s'ils portent une lettre accentuee
        glyphShade(p + c * 8, t, 15); fontT[c] = ovAdd(t);
    }
    for (u16 k = 0; k < (lang == JP ? 1 : 4); k++) for (const char* s = k ? tx(P_PAUSE + k - 1) : ovStage(); *s; s++) if (*s != ' ' && !ovY[*s - 32]) { glyphShade(p + (*s - 32) * 8, t, 9); ovY[*s - 32] = ovAdd(t); }
    MEM_free(ts); glyphShade(ov_note, t, 9); ovNote = ovAdd(t); for (u16 i = 0; i < 6; i++) ovSpark[i] = 0x8000 | ovTile(ovN++);
    ovFade = 0x8000 | ovTile(ovN++); memset(t, 0, sizeof t); t[0] = 0xFFFFFFFF; t[1] = 0x11111111; ovLine = ovAdd(t);
    if (lang == JP) { ovJ = ovN; for (u16 i = 0; i < 12; i++) { u32 g[8]; const u8* q = jp8[J_CODE(tx(P_PAUSE + (i % 6 >> 1)) + (i & 1) * 2)]; for (u16 y = 0; y < 8; y++) g[y] = jBits(q[y]); glyphShade(g, t, i < 6 ? 9 : 15); ovAdd(t); } }      // menu de pause : jaune puis blanc
    jReset(ovN, 2);
}
static void ovPlain(bool on) {                  // dialogues : les memes lettres sur fond noir, puis de nouveau ombrees sans fond ; acces direct
    TileSet* ts = fontGet(); const u32* p = (const u32*)ts->tiles; u32 t[8], u[8];
    for (u16 c = 1; c < FONT_LEN; c++) if (fontT[c]) {
        if (on) for (u16 y = 0; y < 8; y++) { u32 m = p[c * 8 + y]; m |= m >> 1; m |= m >> 2; m &= 0x11111111; t[y] = m * 15 | (0x11111111 & ~m); u[y] = m * 6 | (0x11111111 & ~m); } else glyphShade(p + c * 8, t, 15);
        VDP_loadTileData(t, fontT[c] & 0x7FF, 1, CPU); if (on) VDP_loadTileData(u, SLOT_T(0) + c, 1, CPU);      // les memes en bleu : replique precedente
    }
    MEM_free(ts);
}
static u16 jSlot(u16 n) { return ovTile(jBase + n); }      // signes japonais des titres : a la suite, places dispersees elles aussi
static void NO_INLINE text(const char* s, s16 x, u16 y) {  // les espaces ne touchent pas au plan : boulettes et decor restent visibles
    u16* m = MAPROW0 + (y + 1) * 32 + x;
    while (*s) if (*(const u8*)s & 0x80) { *m++ = 0x8000 | jTile(s); s += 2; } else { u16 t = fontT[*s++ - 32]; if (t) *m = t; m++; }
}
static void textY(const char* s, u16 y) { u16* m = MAPROW0 + (y + 1) * 32 + ((28 - strlen(s)) >> 1); for (; *s; s++, m++) if (*s != ' ') *m = ovY[*s - 32]; }
// ------------------------------------------------------------------ fondu : la meme case dans tout le plan A, un motif toutes les 8 images
enum { OV_NONE, OV_IN, OV_TITLE, OV_BOSS, OV_OUT, OV_BLACK, OV_DEMO };
static u8 ovMode; static u16 ovF;
static void ovFill(void) { u32 v = ((u32)ovFade << 16) | ovFade; u32* m = (u32*)(MAPROW0 + 32); for (u16 y = 0; y < 28; y++, m += 2) { *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; *m++ = v; } }
static void ovPut(const u32* t, u16 tile, u16 n) { DMA_queueDma(DMA_VRAM, (void*)t, (tile & 0x7FF) * 32, n * 16, 2); }
static void ovBlack(void) {                     // noir immediat (chargement) ; acces direct
    u16 o = ovFade; ovFade = 0x8000 | 1; ovFill(); ovFade = o;      // tuile 1 : couleur 1 pleine, jamais remplacee pendant le chargement
    DMA_doDma(DMA_VRAM, MAPROW0 + 32, VR_A, 28 * 32, 2);
}
// ------------------------------------------------------------------ titres : arrivee en 32 images, depart a l'image 192, en etincelles
#define OV_OUTF 192
static u16 ovLines(const char* s, u16 y, bool right, bool put, u16 sp1) {     // lignes separees par '\n' ; right : musique, calee en bas a droite avec sa note jaune
    char b[32]; u16 rows = 1; for (const char* q = s; *q; q++) if (*q == '\n') rows++; if (right) y -= rows - 1;
    for (u16 r = 0; *s; r++, y++) {
        u16 n = 0; while (*s && *s != '\n') b[n++] = *s++; b[n] = 0; if (*s) s++;
        u16 w = tlen(b), x = right ? 27 - w : (28 - w) >> 1;
        if (put) text(b, x, y);
        if (right && !r) { if (put) MAPROW0[(y + 1) * 32 + x - 2] = ovNote; if (sp1) for (u16 k = 0; k < 3; k++) { u16* m = MAPROW0 + (y + k) * 32 + x - 2; if (!*m) *m = ovSpark[3 + k]; } }
        if (sp1) for (u16 k = 0; k < 3; k++) { u16* m = MAPROW0 + (y + k) * 32 + x; for (u16 i = 0; i < w; i++, m++) if (!*m) *m = ovSpark[k]; }
    }
    return rows;
}
static void ovTitles(bool boss) {
    static u8 last; u16 f = ovF++; u16 c = f < OV_OUTF ? f >> 2 : 8 + ((f - OV_OUTF) >> 1); bool sp1 = f < 32 || f >= OV_OUTF, put = f >= 24 && f < OV_OUTF;
    if (f >= OV_OUTF + 32) { ovMode = OV_NONE; return; }
    if (!f) last = 0xFF; if (sp1 && c != last) { last = c; ovPut(ov_spark[c], ovSpark[0], 1); for (u16 i = 1; i < 6; i++) ovPut(ov_spark[c] + i * 8, ovSpark[i], 1); }
    if (!boss) {
        const char* s = ovStage();
        if (put) textY(s, 12); if (sp1) { u16 w = strlen(s); for (u16 k = 0; k < 3; k++) { u16* m = MAPROW0 + (12 + k) * 32 + ((28 - w) >> 1); for (u16 i = 0; i < w; i++, m++) if (!*m) *m = ovSpark[3 + k]; } }
        ovLines(stage_titles[lang][stageN][0], 14, FALSE, put, sp1);
    }
    ovLines(stage_titles[lang][stageN][boss ? 2 : 1], 26, TRUE, put, sp1);
}
static void overlay(void) {                     // une fois par image, apres les boulettes
    switch (ovMode) {
    case OV_IN:   if (ovF >= 72) { ovF = 0; if (demoN) { ovMode = OV_DEMO; return; } ovMode = OV_TITLE; ovTitles(FALSE); return; }
                  if (ovF < 16 ? !ovF : !(ovF & 7)) ovPut(ov_fade[ovF < 16 ? 7 : 8 - (ovF >> 3)], ovFade, 1); ovFill(); ovF++; break;
    case OV_TITLE: ovTitles(FALSE); break;
    case OV_BOSS: ovTitles(TRUE); break;
    case OV_OUT:  ovF++; if (ovF >= 72) ovMode = OV_BLACK; if (ovF >= 8) { if (!(ovF & 7)) ovPut(ov_fade[min(7, (ovF >> 3) - 1)], ovFade, 1); ovFill(); } break;
    case OV_BLACK: ovFill(); break;
    case OV_DEMO: if (++ovF & 48) textY(ovStage(), 13); break;      // jaune, clignotant, pendant toute la demo
    }
}
// ------------------------------------------------------------------ bonus : tout est assombri a 60 %, sauf le texte (PaletteTone 60)
static bool dimmed;
static u16 dim(u16 c) { u16 o = 0; for (u16 h = 1; h <= 9; h += 4) o |= ((((c >> h) & 7) * 154) >> 8) << h; return o; }
static void dimAll(void) { static u16 b[64]; for (u16 i = 0; i < 64; i++) { u16 c = i == PULSE_SLOT && starCol ? starCol : tone ? palBuf[i] : pal_data[i]; b[i] = i == 15 || i == 9 ? c : dim(c); } dimmed = TRUE; toneLock = 1; DMA_queueDma(DMA_CRAM, b + 2, 4, 62, 2); }
// Lignes en couleur du bonus : copies des lettres, teintes, dans les places des boulettes orientees (plus aucune a ce moment). Acces direct : apres hard()
static void bonusInk(void) {
    static const u16 P[4] = {0, 0x0EE0, 0x022E, 0x00E0}; u16 vu[128], n = 0, t0 = lang == JP ? jBase + jN : SLOT_T(0), max = min(128, SLOT_T(stageN == EXTRA ? 2 : 3) - t0);
    for (u16 i = 0; i < blN; i++) if (blC[i]) {
        u16 row[30], x = 0; memset(row, 0, sizeof row);
        for (const char* s = bl[i]; *s; x++) {
            u16 a; if (*(const u8*)s & 0x80) { a = 0x8000 | jTile(s); s += 2; } else a = fontT[*s++ - 32];
            if (a && x < blW[i]) {
                u16 key = (a & 0x7FF) | (blC[i] << 12), k = 0; while (k < n && vu[k] != key) k++;
                if (k == max) { row[x] = a; continue; }      // plus de place : la lettre reste blanche
                if (k == n) {
                    vu[n++] = key; u32 t[8]; VDP_setAutoInc(2); *(vu32*)VDP_CTRL_PORT = VDP_READ_VRAM_ADDR((u32)((a & 0x7FF) * 32)); for (u16 y = 0; y < 8; y++) t[y] = *(vu32*)VDP_DATA_PORT;
                    for (u16 y = 0; y < 8; y++) { u32 m = (t[y] >> 3) & 0x11111111; t[y] = m * blC[i] | (t[y] & 0x11111111 & ~m); }
                    VDP_loadTileData(t, t0 + k, 1, CPU);
                }
                a = TA(3, 0x8000 | (t0 + k));
            }
            row[x] = a;
        }
        memcpy(blM[i], row, 56);
    }
    DMA_queueDma(DMA_CRAM, (void*)P, 49 * 2, 4, 2);
}
static void bonusText(void) {
    for (u16 i = 0; i < blN; i++) if (!blC[i]) text(bl[i], 0, blY[i]); else { u16 *m = MAPROW0 + (blY[i] + 1) * 32, *q = blM[i]; for (u16 x = 28; x--; q++, m++) if (*q) *m = *q; }
}
