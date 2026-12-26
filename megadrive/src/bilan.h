// Bilan apres l'Extra ou une partie perdue (verdict_animate() de TH05) : l'image UDE.PI, les chiffres a droite, puis le titre et le conseil une seconde plus tard.
// Calcul : biCalc() dans ending.h ; police etroite de la salle de musique. Donnees : gen/bilan.py. Inclus par main.c, apres salle.h.
#include "bilan_data.h"
#define T_BIT (T_PIC + N_BILAN)
#define BI_X  19                                // 21 colonnes de texte a partir de la 19e, 21 rangees a partir de la 4e
#define BI_W  21
#define BI_H  21
#define biB   ((u8*)bullets)                    // un bit par pixel, range par tuiles
static u8 biCol[BI_H * 8];
_Static_assert(sizeof bullets >= BI_W * BI_H * 8 && T_BIT + BI_W * BI_H <= VR_A / 32, "bilan");
static void biLine(u16 y, u8 col) {             // la ligne de texte preparee dans smL se pose a la hauteur y de l'ecran
    y -= 32; for (u16 k = 0; k < 8; k++, y++) { biCol[y] = col; u8* d = biB + mulu(y >> 3, BI_W * 8) + (y & 7); for (u16 x = 0; x < BI_W; x++, d += 8) *d |= smL[k][x]; }
    memset(smL, 0, sizeof smL);
}
static void biRow(u16 r, u32* d) { const u8* b = biB + r * BI_W * 8; for (u16 x = 0; x < BI_W; x++) for (u16 y = 0; y < 8; y++) *d++ = jBits(*b++) & (0x11111111UL * biCol[r * 8 + y]); }
static void biShow(void) { for (u16 r = 0; r < BI_H; r++) { biRow(r, ePix); VDP_loadTileData(ePix, T_BIT + r * BI_W, BI_W, DMA); } }
static u16 biStr(u16 x, const char* s, bool put) {      // comme smStr, avec les lettres accentuees de la langue
    for (; *s; s++) {
        u16 c = *(const u8*)s; if (c & 0x80) { x = smCh(x, 0x8000 | J_CODE(s), put); s++; continue; }
        c -= 32; for (const u8* a = lang_etr[lang]; a && *a; a += 2) if (*a == c) { c = a[1]; break; }
        x = smCh(x, c, put);
    }
    return x;
}
static void biMid(const char* s, u16 a, u16 b) { u16 w = biStr(0, s, FALSE), l = b - a; biStr(w < l ? a + ((l - w) >> 1) : a, s, TRUE); }
static void biText(u16 y, const char* a, const char* v) { biStr(8, a, TRUE); u16 w = smStr(0, v, FALSE); smStr(158 - w, v, TRUE); biLine(y, 15); }
static void biItem(u16 k, u8 col) {              // 0 titre, 1 a 10 chiffres, 11 niveau, 12 et 13 les deux phrases
    if (!k) { biMid(tx(V_TITLE), 8, 158); biLine(36, 15); } else if (k < 11) biText(36 + k * 12, tx(V_L0 + k - 1), bilan[k - 1]); else if (k == 11) biText(172, tx(V_SKILL), biSkill);
    else if (biFlou) { if (k == 12) { biMid(tx(V_UNDEF), 2, 160); biLine(184, col); } } else { biMid(tx(U_0 + (k == 12 ? biN : biA)), 2, 160); biLine(k == 12 ? 184 : 192, col); }
}
static void biScreen(void) {
    endScreen(FALSE); jOpaque = 0; memset(smL, 0, sizeof smL); memset(bullets, 0, sizeof bullets); vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    pkTiles(bilan_tiles, T_PIC, N_BILAN); for (u16 i = 0; i < 1120; i++) VDP_setTileMapXY(BG_B, TA(0, T_PIC + bilan_map[i]), i % 40, i / 40);
    biShow(); for (u16 i = 0; i < BI_W * BI_H; i++) VDP_setTileMapXY(BG_A, TA(1, 0x8000 | (T_BIT + i)), BI_X + i % BI_W, 4 + i / BI_W);
    memcpy(ePal, bilan_pal, 32); ePal[16 + 15] = 0x0446; ePal[16 + 14] = 0x022A;      // brun et rouge des textes d'origine, un peu fonces : lettres deux fois plus fines
    biCalc(); lastV = vtimer; dbg[7] = 0xE001; eFast = 0; eFade(FALSE, E_BLACK, 4);
    for (u16 i = 0; i < 12; i++) biItem(i, 14); biShow(); lastV = vtimer; eWait(64); biItem(12, 14); biItem(13, 14); biShow(); lastV = vtimer;
    dbg[7] = 0xE002; joyOld = joy; do endFrame(); while (!eKey());
    if (lost) XGM2_fadeOutAndStop(90); eFade(TRUE, E_BLACK, 2); if (lost) musicEnd(); joyOld = joy; memset(bullets, 0, sizeof bullets);
}
