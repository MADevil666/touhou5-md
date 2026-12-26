// Decor anime des bombes (bomb_reimu, bomb_marisa, bomb_mima, bomb_yuuka) : illustration en plein ecran dans le plan B, avec sa propre table (VR_B2), si bien que
// le decor du niveau reste intact dessous. Ses tuiles prennent la place de celles du decor, chargees puis rendues derriere un ecran blanc.
#define T_FX 1344                               // effets, jusqu'a 80 tuiles : place des kunais, absents pendant une bombe ; 1280-1343 = table VR_B2
#define P_CHUNK 116
static const struct { const u32* t; const u16* m; const u32* f; u16 n, nf; } BP[4] = {
    {bomb_tiles0, bomb_map0, bomb_fx0, sizeof bomb_tiles0 / 32, sizeof bomb_fx0 / 32}, {bomb_tiles1, bomb_map1, bomb_fx1, sizeof bomb_tiles1 / 32, sizeof bomb_fx1 / 32},
    {bomb_tiles2, bomb_map2, bomb_fx2, sizeof bomb_tiles2 / 32, sizeof bomb_fx2 / 32}, {bomb_tiles3, bomb_map3, bomb_fx3, sizeof bomb_tiles3 / 32, sizeof bomb_fx3 / 32}};
static u8 hAng;
static struct { s16 x[8], y[8], vx, vy; } bStar[6]; static struct { s16 x, y; u8 t; } bRing[8];     // cercles de Reimu : 17 images, de 4 a 132 pixels PC-98 de rayon
static struct { s16 x, y, r; u8 a; } bRay[8];   // rayons de Marisa, disques de Mima
static void picTone(s16 p) { s16 k = p <= 100 ? 0 : ((p - 100) * 21) >> 8; toneLock = 0; setTone(k > 8 ? 8 : k); toneLock = 1; }     // PaletteTone 100 a 200 -> 0 a 8
static void cover(void) { u32* d = (u32*)(MAPROW0 + 32); const u32 v = 0x000F000F; for (u16 r = 0; r < 28; r++) { for (u16 i = 0; i < 14; i++) *d++ = v; d += 2; } }
static void volet(u16 k) {                      // seize masques : des carres blancs recouvrent peu a peu le decor
    const u32* m = bomb_mask + k * 28; u16* d = MAPROW0 + 32;
    for (u16 r = 0; r < 28; r++) { u32 v = *m++; for (u16 i = 0; i < 28; i++, d++) { if ((s32)v < 0) *d = 15; v <<= 1; } d += 4; }
}
static void picOff(void) {                      // arret immediat (dialogue, arrivee du boss) : les tuiles du decor reviennent tout de suite
    if (!pic || pic == P_DONE) return;
    hard(); DMA_waitCompletion(); VDP_loadTileData(st0->bg, T_STAGE, st0->nBg, DMA); if (bbN) VDP_loadTileData(bbT, T_BOSSBG, bbN, DMA); fxLoad(); DMA_flushQueue();
    pubB = VR_B; *(vu16*)VDP_CTRL_PORT = 0x8400 | (VR_B >> 13); toneLock = 0; setTone(0); pic = P_DONE;
}
static void disc(s16 cx, s16 cy, s16 r) {       // disque blanc dans le plan A : cases pleines, bords choisis selon les coins couverts
    static u8 hw[80]; static s16 il[30], ir[30]; s16 n = 0, h = r;
    for (s16 y = 0; y <= r; y++) { hw[y] = h; n += 2 * y + 1; while (n > 0 && h) { n -= 2 * h - 1; h--; } }      // demi-largeur a chaque hauteur : h2 <= r2 - y2
    for (s16 j = 0; j < 29; j++) {
        s16 dy = (j << 3) - cy; if (dy < 0) dy = -dy; il[j] = 40; ir[j] = -1; if (dy > r) continue;
        s16 w = hw[dy], a = (cx - w + 7) >> 3, b = (cx + w) >> 3; if (a <= b && b >= 0 && a <= 28) { il[j] = a < 0 ? 0 : a; ir[j] = b > 28 ? 28 : b; }
    }
    for (u16 j = 0; j < 28; j++) {
        s16 a = il[j], b = ir[j], c = il[j + 1], d = ir[j + 1]; if (b < 0 && d < 0) continue;
        s16 lo = (a < c ? a : c) - 1, hi = b > d ? b : d; if (lo < 0) lo = 0; if (hi > 27) hi = 27;
        u16* m = MAPROW0 + 32 + (j << 5) + lo; const s16 p = a > c ? a : c, q = b < d ? b : d;
        for (s16 i = lo; i <= hi; i++, m++) {
            if (i == p) while (i < q && i < 28) { *m++ = 15; i++; }
            if (i > hi) break;
            u16 k = (i >= a && i <= b) | (i + 1 >= a && i + 1 <= b) << 1 | (i >= c && i <= d) << 2 | (i + 1 >= c && i + 1 <= d) << 3;
            if (*m == 15 || !k) continue;
            if (*m) k |= *m - T_FX + 1;
            *m = k == 15 ? 15 : T_FX + k - 1;
        }
    }
}
// Cercle qui grandit, dans le plan A : cases du bord toutes pretes, centre arrondi au coin de case le plus proche
#define T_ARC (T_FX + 32)                       // 16 coins haut-gauche, 16 traits haut-bas, 16 traits gauche-droite
static __attribute__((noinline, optimize("O2"))) void ring(s16 cx, s16 cy, u16 t) {
    cx = (cx + 4) >> 3; cy = (cy + 4) >> 3; const u16 *q = bomb_ring + bomb_ring_off[t] * 3, *e = bomb_ring + bomb_ring_off[t + 1] * 3; u16* const m = MAPROW0 + 32;
    while (q < e) {
        s16 i = *q++, j = *q++; u16 k = T_ARC + *q++; const u16 r = cx + i, l = cx - 1 - i, d = cy + j, u = cy - 1 - j;
        if (d < 28) { u16* p = m + (d << 5); if (r < 28) p[r] = k; if (l < 28) p[l] = k ^ 0x800; }
        if (u < 28) { u16* p = m + (u << 5); k ^= 0x1000; if (r < 28) p[r] = k; if (l < 28) p[l] = k ^ 0x800; }
    }
}
static void bombPic(void) {                     // une fois par image, plan A deja efface
    if (pic == P_DONE) { if (!bombT) pic = 0; return; }
    if (!bombT && !pic) return;
    const u16 T = charas[chr].bombT, e = charas[chr].bombPull, f = bombT ? T - bombT - 1 : T; const bool lent = chr == REIMU || chr == YUUKA;
    if (lent && f < 27) { volet(f >> 1); return; }
    if (!pic) { pic = P_LOAD; fxOk = 0; picStep = 0; slotK[0] = slotK[1] = slotK[2] = 0xFF; for (u16 i = 0; i < 4; i++) { ctx.dtab[i] = NULL; ktSet(i); } }
    if (pic == P_LOAD) {
        cover(); u16 o = picStep++ * P_CHUNK, n = BP[chr].n;
        if (o < n) { DMA_queueDma(DMA_VRAM, (void*)(BP[chr].t + o * 8), (T_STAGE + o) * 32, min(n - o, P_CHUNK) * 16, 2); if (o + P_CHUNK < n || BP[chr].nf > 40) return; }
        DMA_queueDma(DMA_VRAM, (void*)BP[chr].m, VR_B2, 1024, 2); DMA_queueDma(DMA_VRAM, (void*)BP[chr].f, T_FX * 32, BP[chr].nf * 16, 2);
        pubB = VR_B2; pic = P_SHOW; tone = 0xFF; picTone(100); memset(bRay, 0, sizeof bRay); memset(bRing, 0, sizeof bRing); bRay[0].a = 0; hAng = 0;
        if (chr == REIMU) for (u16 i = 0; i < 6; i++) {
            s16 x = SP(32 + mulu(rnd(), 320) / 256), y = SP(mulu(rnd(), 368) / 256); for (u16 k = 0; k < 8; k++) { bStar[i].x[k] = x; bStar[i].y[k] = y; }
            vel(&bStar[i].vx, &bStar[i].vy, 0x40 + (rnd() * 48 >> 8) - 24, 160 + (rnd() >> 1));
        }
        return;
    }
    if (pic == P_SHOW && f >= e) { pic = P_BACK; picStep = 0; }
    if (f >= e) picTone(192 - (f - e) * (lent ? 3 : 6));
    if (pic == P_BACK) {
        cover(); u16 o = (picStep - 1) * P_CHUNK;
        if (!picStep) { DMA_queueDma(DMA_VRAM, (void*)st0->bg, T_STAGE * 32, st0->nBg * 16, 2); o = 0; if (bbN) { picStep++; return; } }
        if (o < bbN) DMA_queueDma(DMA_VRAM, (void*)(bbT + o * 8), (T_BOSSBG + o) * 32, min(bbN - o, P_CHUNK) * 16, 2);
        picStep++; if (o + P_CHUNK >= bbN) { pubB = VR_B; pic = P_END; }
        return;
    }
    if (pic == P_END) { if (!fxOk) fxLoad(); if (!bombT) { toneLock = 0; setTone(0); pic = 0; } return; }
    // illustration affichee
    if (lent && f <= 64) picTone(196 - (f - 32) * 3);
    if (chr == MARISA) { if (f < 16) picTone(196 - f * 6); else picTone(f & 3 ? 100 : 170); }
    else if (chr == REIMU) { for (u16 i = 0; i < 8; i++) if (bRing[i].t) { u16 t = bRing[i].t++; if (t > 17) bRing[i].t = 0; else ring(bRing[i].x, bRing[i].y, t - 1); } }
    else if (chr == YUUKA && f > 64) { if (!(f & 3)) picTone(150); else if ((f & 3) == 2) picTone(100); }
    else if (chr == MIMA) {
        picTone(100 + f);
        if (!(f & 3)) { u16 k = (f >> 2) & 7; bRay[k].r = 256; bRay[k].a = rnd(); }
        for (u16 i = 0; i < 8; i++) if (bRay[i].r >= 4) { s16 gx, gy, r = bRay[i].r; vel(&gx, &gy, bRay[i].a, (r * 7) / 12); disc(112 + gx, 62 + gy, (r * 7) / 24); bRay[i].r = r - 16; }
    }
}
static void bombSprites(void) {                 // derriere les personnages : en fin de liste
    if (pic != P_SHOW) return;
    const u16 f = charas[chr].bombT - bombT - 1;
    if (chr == REIMU) {
        for (u16 i = 0; i < 6; i++) {
            s16 *x = bStar[i].x, *y = bStar[i].y; for (u16 k = 7; k; k--) { x[k] = x[k - 1]; y[k] = y[k - 1]; }
            x[0] += bStar[i].vx; y[0] += bStar[i].vy; if (x[0] <= SP(32) || x[0] >= SP(352)) bStar[i].vx = -bStar[i].vx; if (y[0] >= SP(400)) y[0] -= SP(400);
            spr(PX(x[0] - SP(32)) + 3, PX(y[0] - SP(16)) + 3, SZ(4, 4), TA(0, T_FX));
            if (f <= 112 && (f & 7) == i) for (u16 k = 0; k < 8; k++) if (!bRing[k].t) { bRing[k].x = PX(x[0]); bRing[k].y = PX(y[0] + SP(16)); bRing[k].t = 1; break; }
        }
        for (u16 k = 2; k < 7; k += 2) for (u16 i = 0; i < 6; i++) spr(PX(bStar[i].x[k] - SP(32)) + 3, PX(bStar[i].y[k] - SP(16)) + 3, SZ(4, 4), TA(0, T_FX + 16));
    } else if (chr == MARISA && f >= 16) {
        if (!(f & 3)) { u16 k = ((f - 16) >> 2) & 7; bRay[k].x = px; bRay[k].y = py; bRay[k].r = 24; if (!(f & 15)) sparkRing(SP(0) + T106(FX(px)), T106(FX(py)), 3); }
        for (u16 i = 0; i < 8; i++) if (bRay[i].r >= 4) {
            s16 r = bRay[i].r--, x = bRay[i].x, y = bRay[i].y; u16 h = (r * 7) / 24, k = h > 6 ? 0 : h < 2 ? 5 : 7 - h;
            spr(x - 16, y - 16, SZ(4, 4), TA(0, T_FX + (r >= 14 ? 48 : 64)));
            for (y -= 32; y > -32; y -= 32) spr(x - 8, y, SZ(2, 4), TA(0, T_FX + (k << 3)));
        }
    } else if (chr == MIMA) {
        u16 r = ((224 - f) * 7) / 12; for (u16 i = 0; i < 32; i++) { s16 gx, gy; vel(&gx, &gy, i << 3, r); spr(108 + gx, 58 + gy, SZ(1, 1), TA(0, T_DOT)); }
    } else if (chr == YUUKA) {
        u16 r = ((16 + (f - 32) * 2) * 7) / 12;
        for (u16 i = 0; i < 16; i++) { s16 gx, gy; vel(&gx, &gy, hAng + (i << 4), r); gx += 96; gy += 87; if (gx >= 0 && gx <= PF - 32 && gy >= 0 && gy <= 192) spr(gx, gy, SZ(4, 4), TA(0, T_FX)); }
        hAng += 2;
    }
}
