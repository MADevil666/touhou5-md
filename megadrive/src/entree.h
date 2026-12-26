// Entree des boss (boss_bg_render de TH05) : pendant la phase 1, un motif de cases fait passer du decor du niveau a celui du boss. Inclus par main.c, avant extra.h.
#include "entree_data.h"
static u16 hexBuf[28 * 32];                     // plan B compose : ici, puis fond d'Alice (extra.h)
static u8 bbOn, bbCel;                          // transition en attente ou en cours ; etape affichee
static void bossTiles(void) {                   // avant le dialogue : les tuiles du boss ont leur propre place, le decor du niveau reste affiche
    picOff(); hard(); bbT = st0->bossBg; bbN = st0->nBossBg; VDP_loadTileData(st0->bossBg, T_BOSSBG, st0->nBossBg, DMA); scEnd = 1; bbOn = 1; bbCel = 0xFF;
}
static void bossMapNow(void) { hard(); DMA_doDma(DMA_VRAM, (void*)st0->bossMap, VR_B, 1024, 2); scPix = 0; }
static void entrance(void) {                    // une fois par image, apres le boss
    static const u8 C[N_STAGES] = {0, PULSE_SLOT, 15, EDGE1, 15, 15, 15}, M[N_STAGES] = {0, 1, 2, 3, 4, 5, 3};      // case pleine du motif (tuiles systeme unies : bleu du ciel, blanc, bleu pale) ; motif : celui du niveau 4 sert aussi a l'Extra
    if (!bbOn || !bossPhase) return;
    const u16 n = stageN; u16 c = bossPhase > 1 ? 16 : n ? bo.f >> 2 : bo.f >> 1; if (c >= 16) { c = 16; bbOn = 0; if (n >= 5) return; }      // Shinki et Alice Extra ont ensuite leur propre fond
    if (c == bbCel) return;
    if (bbCel == 0xFF) DMA_queueDma(DMA_VRAM, (void*)(st0->bossMap + 28 * 32), VR_B + 28 * 64, 128, 2);      // rangees cachees, visibles d'un ou deux pixels quand l'ecran tremble
    bbCel = c; scPix = 0;
    if (n == EXTRA || (n == 5 && c >= 8)) pal0 = 0;
    if (n == 1 && c >= 8) { pal0 = 0; memset(star, 0, sizeof star); }
    static u16 plein[28], vide[28]; const u32* m = entree_mask + (M[n] * 16 + c) * 23; u16* d = hexBuf;
    for (u16 x = 0; x < 28; x++) plein[x] = C[n];
    for (u16 y = 0; y < 28; y++, d += 4) {
        const u16 *b = st0->bossMap + (y << 5), *a = plein, *s = b;
        if (n == EXTRA) s = vide;
        else if (n == 5) { if (c >= 8) s = vide; }
        else if (!n || c < 8) { u16 r = 27 - y + (scMD >> 8); if (r < st0->nSec * 5) s = st0->rows + (st0->sections[r / 5] * 5 + 4 - r % 5) * 32; else s = vide; }
        if (!n) a = b;                          // Sara : le motif decouvre directement son decor
        u32 v = c == 16 ? n ? 0 : 0xFFFFFFFF : m[min(y * 6 / 7, 22)];
        for (u16 x = 28; x--; a++, s++, v <<= 1) *d++ = (s32)v < 0 ? *a : *s;
    }
    DMA_queueDma(DMA_VRAM, hexBuf, VR_B, 28 * 32, 2);
}
