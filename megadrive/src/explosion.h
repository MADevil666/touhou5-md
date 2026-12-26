// Effets de combat de TH05 : anneaux d'etincelles des changements de phase, grande explosion, defaite des mini-boss, cercle magique du premier. Inclus par main.c, apres hurtBoss().
#define T_RING   T_BOOM                         // grand anneau, 4x4 tuiles, palette 1
#define T_KILL   (T_BOOM + 16)                  // ennemi detruit : 4 images de 3x3 tuiles, palette 2 ; les 4 suivantes : T_KILL2
#define T_SMALLX (T_BOOM + 52)                  // petit anneau, 2x2 tuiles, palette 1
#define SILH(hurt) ((hurt) ? 0x2000 : 0)        // de la palette 2 a la 3, toute blanche : silhouette d'une cible touchee, comme super_roll_put_1plane
// Effets loges en haut de la zone du decor de boss : hors service quand ce decor (niveau 5, Extra) ou une illustration de bombe les recouvre
#define T_KILL2  (T_DYN - 36)                   // fin de l'explosion d'ennemi : 4 images de 3x3 tuiles
#define T_SPLASH (T_KILL2 - 25)                 // eclaboussure des objets : quarts de cercle, 4 x 1, 3 x 4 et 9 tuiles
#define T_MIR    (T_SPLASH - 26)                // niveau 3 : quart de cercle ou de disque en cours (25 tuiles), fil du bouclier
#define T_ORB    (T_SPLASH - 38)                // niveau 6 : quarts de disque de 4x4, 3x3, 3x3 et 2x2 tuiles
static void fxLoad(void) {
    fxOk = T_BOSSBG + bbN <= T_SPLASH; if (!fxOk) return;
    DMA_queueDma(DMA_VRAM, (void*)kill_tiles, T_KILL2 * 32, 36 * 16, 2); DMA_queueDma(DMA_VRAM, (void*)splash_tiles, T_SPLASH * 32, 25 * 16, 2);
    if (stageN == 2) DMA_queueDma(DMA_VRAM, (void*)(miroir_tiles + miroir_off[17] * 8), (T_MIR + 25) * 32, 16, 2); else if (stageN == 5) DMA_queueDma(DMA_VRAM, (void*)disque_tiles, T_ORB * 32, 38 * 16, 2);
}
static void quad4(s16 x, s16 y, u16 n, u16 at) {      // image symetrique : un quart de n x n tuiles et ses miroirs
    const u16 z = SZ(n, n); const s16 w = n << 3; spr(x, y, z, at); spr(x - w, y, z, at | 0x800); spr(x, y - w, z, at | 0x1000); spr(x - w, y - w, z, at | 0x1800);
}
#define NSPL 8
static struct { u8 t; s16 x, y; } spl[NSPL]; static u8 splI, splN;
static void splashAdd(s16 X, s16 Y) { u16 i = splI; splI = (i + 1) & (NSPL - 1); if (spl[i].t) return; spl[i].t = 1; spl[i].x = PX(X); spl[i].y = PX(Y); splN++; }
static void splashDraw(void) {                  // 32 points blancs, de 2 a 30 pixels PC-98 de rayon en 15 images
    static const u8 T[8] = {0, 1, 2, 3, 4, 8, 12, 16}, N[8] = {1, 1, 1, 1, 2, 2, 2, 3};
    if (splN) for (u16 i = 0; i < NSPL; i++) if (spl[i].t) { u16 k = spl[i].t >> 1; if (fxOk && spi < 72) quad4(spl[i].x, spl[i].y, N[k], TA(2, T_SPLASH + T[k])); if (++spl[i].t > 15) { spl[i].t = 0; splN--; } }
}
enum { ET_CIRCLE, ET_NW_SE, ET_SW_NE, ET_HORIZ, ET_VERT };
static u8 slowMo, shake, shakeA, blast;         // grande explosion : 64 images au ralenti (une sur deux) ; secousse : duree, amplitude ; blast : etape 1 a 8 de la boule qui remplace le boss
static u8 bigF;                                 // images depuis la grande explosion (eclaircissement), 0 = rien
static struct { u8 t; s16 x, y, r; } big, md;   // grand anneau ; mini-boss vaincu (r : angle)
static struct { u8 t; s16 x, y, vx[32], vy[32], dx[32], dy[32]; } ex[2];      // 64 points : 32 et leurs symetriques ; 10.6
static void setTone(u16 k);
static void shk(u8 n, u8 a) { shake = n; shakeA = a; }
static __attribute__((noinline, optimize("Os"))) void explSmall(s16 X, s16 Y, u8 type) {
    static const u8 R[5][2] = {{11, 11}, {11, 11}, {11, 11}, {13, 7}, {7, 13}}, O[5] = {0, 32, 224, 0, 0};
    u16 k = ex[0].t ? 1 : 0; ex[k].t = 1; ex[k].x = FX(PX(X) - 8); ex[k].y = FX(PX(Y) - 8);
    s16 rx = mul16(R[type][0], 112) / 3, ry = mul16(R[type][1], 112) / 3;      // pixels PC-98 -> 10.6
    for (u16 i = 0; i < 32; i++) { u8 a = i << 2, b = a + O[type]; ex[k].vx[i] = mul16(sin_tab[a + 64], rx) >> 8; ex[k].vy[i] = mul16(sin_tab[b], ry) >> 8; }
    memset(ex[k].dx, 0, sizeof ex[k].dx + sizeof ex[k].dy); se(SE_BLAST);
}
static void explBig(s16 X, s16 Y) { big.t = 1; big.x = PX(X) - 16; big.y = PX(Y) - 16; bigF = 1; blast = 1; slowMo = 1; shk(12, 2); se(SE_BIG); }
static NO_INLINE void explDraw(void) {          // en dernier ; si la place manque, une moitie a chaque image
    for (u16 k = 0; k < 2; k++) if (ex[k].t) {
        const u16 odd = frame & 1, all = spi < 16; const s16 cx = ex[k].x, cy = ex[k].y; VDPSprite* o = sp; u16 n = spi;
        s16 *dx = ex[k].dx, *dy = ex[k].dy; const s16 *vx = ex[k].vx, *vy = ex[k].vy;
        for (u16 i = 0; i < 32; i++) {
            s16 a = *dx += *vx++, b = *dy += *vy++; dx++; dy++; if (!all && ((i & 1) == odd)) continue;
            for (u16 s = 0; s < 2; s++, a = -a, b = -b) {
                s16 x = (cx + a) >> 6, y = (cy + b) >> 6; if (n >= 80 || (u16)(x + 15) >= PF + 15 || (u16)(y + 15) >= 224 + 15) continue;
                o->y = y + 128; ((u16*)o)[1] = (SZ(2, 2) << 8) | ++n; o->attribut = TA(1, T_SMALLX); o->x = x + 128; o++;
            }
        }
        sp = o; spi = n; if (++ex[k].t > 32) ex[k].t = 0;
    }
    if (big.t) {
        s16 r = big.t * 7; for (u16 i = 0; i < 256; i += 16) spr(big.x + (mul16(sin_tab[i + 64], r) >> 8), big.y + (mul16(sin_tab[i], r) >> 8), SZ(4, 4), TA(1, T_RING));
        if (++big.t > 32) big.t = 0;
    }
    if (bigF) { static const u8 K[17] = {0, 4, 0, 4, 0, 4, 0, 4, 4, 3, 3, 2, 2, 1, 1, 0, 0}; setTone(K[bigF]); if (++bigF > 16) bigF = 0; }      // l'image s'eclaircit : 150 une image sur deux, puis 148 a 106
    if (md.t) {                                 // mini-boss vaincu : 16 boules sur un cercle, qui se creusent en 128 images
        u16 c = md.t >> 4, r = md.t < 48 ? md.t : 48; if (md.t >= 48) md.r++; r = (r * 7) / 12;
        for (u16 i = 0; i < 16; i++) { u8 a = md.r + (i << 4); spr(md.x + (mul16(sin_tab[a + 64], r) >> 8), md.y + (mul16(sin_tab[a], r) >> 8), SZ(3, 3), TA(2, c < 4 ? T_KILL + c * 9 : T_DYN + 12)); }
        if (++md.t == 128) md.t = 0; else if (md.t >= 64 && !(md.t & 15)) DMA_queueDma(DMA_VRAM, (void*)(kill_tiles + ((md.t >> 4) - 4) * 72), (T_DYN + 12) * 32, 144, 2);
    }
}
static u32 dbl(u16 v) { u32 t = (v | ((u32)v << 8)) & 0x00FF00FF; t = (t | (t << 4)) & 0x0F0F0F0F; return t | (t << 4); }
static __attribute__((noinline, optimize("Os"))) void blastTiles(u16 tile) {    // la boule de l'etape blast, pixels doubles, a la place des 36 tuiles du boss
    u16 c = blast - 1; const u32* s = c < 4 ? gfx_tiles + (T_KILL - TILE_USER_INDEX + c * 9) * 8 : kill_tiles + (c - 4) * 72; u32* d = ePix;
    for (u16 q = 0; q < 4; q++) for (u16 x = 0; x < 3; x++) for (u16 y = 0; y < 3; y++) {
        u16 X = x + (q & 1 ? 3 : 0), Y = y + (q & 2 ? 3 : 0); const u16* p = (const u16*)(s + ((X >> 1) * 3 + (Y >> 1)) * 8 + (Y & 1 ? 4 : 0)) + (X & 1);
        for (u16 l = 0; l < 4; l++, p += 2) { u32 v = dbl(*p); *d++ = v; *d++ = v; }
    }
    DMA_queueDma(DMA_VRAM, ePix, tile * 32, 576, 2);
}
static __attribute__((noinline, optimize("Os"))) void rondDark(u16 k) {         // cercle du premier mini-boss avant le combat : anneau noir, boules bleues ; une image a la fois dans le tampon des textes
    const u32* s = rond_tiles + k * 200; u32* d = ePix + k * 200;
    for (u16 i = 200; i--;) { u32 v = *s++, w = v & (v >> 1), m = v | (v >> 1); m |= m >> 2; m &= 0x11111111; w &= (w >> 2) & 0x11111111; *d++ = m + w * 12; }
}
