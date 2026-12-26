// Image de chargement, au debut de chaque niveau et de chaque demo (eyecatch_animate() de TH04/TH05) : le titre au centre du terrain noir, tout l'ecran sort du noir,
// puis le niveau se charge. L'original la montrait le temps de lire la disquette ; ici elle reste une seconde. Donnees : gen/oeil.py. Inclus par main.c, avant playStage().
#include "oeil_data.h"
#define OEIL_F 60                               // images affichees, fondu de 16 compris
static void oeil(void) {                        // plan A deja noir (ovBlack)
    u32 f0 = frame; u16 s0 = res.slow, d5 = dbg[5]; static u16 c[64];
    hard(); memset(c, 0, sizeof c); DMA_doDma(DMA_CRAM, c, 0, 64, 2); pkTiles(oeil_tiles, T_STAGE, N_OEIL);
    for (u16 i = 0; i < 220; i++) MAPROW0[32 + (9 + divu(i, 22)) * 32 + 3 + modu(i, 22)] = 0x8000 | TA(3, T_STAGE + oeil_map[i]);
    VDP_setVerticalScroll(BG_A, 0); VDP_setHorizontalScroll(BG_A, 0);      // laisses par les menus
    for (frame = 0; frame < 16; frame++) hud();      // panneau complet d'emblee, comme hud_put()
    endFrame();                                 // defilement et panneau en place, tout est encore noir
    DMA_doDma(DMA_VRAM, MAPROW0 + 32, VR_A, 28 * 32, 2); lastV = vtimer;
    for (u16 f = 0; f < OEIL_F; f++) {
        u16 k = (f >> 1) + 1; if (!(f & 1) && k <= 8) {
            for (u16 i = 16; i < 64; i++) { u16 v = i < 32 ? pal_data[i] : i < 48 ? 0 : oeil_pal[i - 48], o = 0; for (u16 h = 1; h <= 9; h += 4) o |= (mulu((v >> h) & 7, k) >> 3) << h; c[i] = o; }
            DMA_queueDma(DMA_CRAM, c + 16, 32, 48, 2);
        }
        endFrame();
    }
    frame = f0; res.slow = s0; dbg[5] = d5;     // les demos repartent de la meme image
}
