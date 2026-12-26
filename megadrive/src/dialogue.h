// Dialogues de TH05 (dialog.cpp) : deux boites, le boss en haut a gauche et le joueur en bas a droite, ouvertes en trois trames ; texte progressif,
// replique precedente en bleu, eclair blanc a l'arrivee d'un boss. Rangees de l'ecran : boss 13-17, joueur 21-25. Inclus par main.c.
#define DLG_W 24                                // largeur des boites ; le texte occupe 19 colonnes a cote du visage
#define JD_W 18                                 // japonais : 18 signes par ligne, trois lignes de 12 pixels ; deux lignes voisines partagent la rangee du milieu
#define JD_T(b) (!(b) ? SLOT_T(0) : stageN == EXTRA ? T_ENEMY + 128 : SLOT_T(0) + JD_W * 6)
static const char* dlgS[2]; static u16 dlgN[2], dlgBox; static u8 dlgB[2], dlgF[2], dlgShow;      // par boite : texte, signes montres, bleu, visage ; dlgShow : boss apparus
static void dlgFrame(void) {                    // une image du dialogue
    map_clear(MAPROW0);
    if (dlgBox) for (u16 b = 0; b < 2; b++) {
        u16* m = MAPROW0 + (b ? 14 : 22) * 32 + (b ? 1 : 3); for (u16 y = 0; y < 5; y++) for (u16 x = 0; x < DLG_W; x++) m[y * 32 + x] = dlgBox;
        const char* s = dlgS[b]; if (!s) continue; if (!b) m += 5;
        if (lang == JP) { u16 t = 0x8000 | JD_T(b); for (u16 x = 0; x < JD_W; x++, m++, t += 3) { m[0] = t; m[32] = t + 1; m[64] = t + 2; m[96] = t + JD_W * 3; m[128] = t + JD_W * 3 + 1; } continue; }
        u16* l = m; for (u16 n = dlgN[b]; n; s++) { if (*s < 32) { l += 32; m = l; continue; } u16 c = *s - 32, g = fontT[c]; if (g) *m = dlgB[b] ? 0x8000 | (SLOT_T(0) + c) : g; m++; n--; }
    }
    sp = spBuf; spi = 0; for (u16 b = 0; b < 2; b++) if (dlgF[b] < 15) { u16 t = 0x8000 | TA(b ? 2 : 1, T_ENEMY + b * 64); for (u16 i = 0; i < 4; i++) spr((b ? 160 : 0) + (i & 1) * 32, (b ? 80 : 144) + (i >> 1) * 32, SZ(4, 4), t + i * 16); }
    dynTiles(); playerSpr(1);
    if (dlgShow && bo.kind >= B_SARA) { if (dlgShow == 1 && (bo.kind == B_DUO || bo.kind == B_YUMEKO)) drawBoss(&b2, TA(2, T_BOSS2)); else drawBig(); }      // deux boss : le second arrive avec le second eclair
    drawStars(); hud(); flush(FALSE); endFrame();
}
static void dlgFlash(bool slow) {               // palette_white_out puis palette_white_in : 17 pas chacun, ou blanc immediat
    dlgS[0] = dlgS[1] = NULL; for (u16 i = slow ? 1 : 16; i <= 16; i++) { setTone(i >> 1); dlgFrame(); }
    dlgShow++; for (u16 i = 17; i--;) { setTone(i >> 1); dlgFrame(); }
}
static void dlgBlue(u16 b) {                    // japonais : la couleur est dans les tuiles, la boite est redessinee en deux images
    const char* s = dlgS[b]; u16 x = 0, y = 0; memset(jc, 0, sizeof jc); memset(jCol, 6, sizeof jCol);
    for (u16 n = dlgN[b]; n; ) if (*s < 32 && *s > 0) { s++; y++; x = 0; } else { jc[y][x++] = J_CODE(s) + 1; s += 2; n--; }
    for (u16 k = 0; k < 2; k++) { u32* d = ePix + k * JD_W * 24; jDraw(d, k, 0, JD_W, 0x11111111); DMA_queueDma(DMA_VRAM, d, (JD_T(b) + k * JD_W * 3) * 32, JD_W * 48, 2); dlgFrame(); }
}
static bool dialog(const Page* p, const u8* mus) {     // vrai si la musique du boss a demarre pendant le dialogue ; un appui (tir, Start) par replique ; touche tenue = texte rapide ; B maintenu = defilement rapide
    static const u32 mesh[3][8] = {
        {0x10001000, 0x01000100, 0x00100010, 0x00010001, 0x10001000, 0x01000100, 0x00100010, 0x00010001},
        {0x11001100, 0x01100110, 0x00110011, 0x10011001, 0x11001100, 0x01100110, 0x00110011, 0x10011001},
        {0x11101110, 0x01110111, 0x10111011, 0x11011101, 0x11101110, 0x01110111, 0x10111011, 0x11011101}};
    picOff(); bool jp = lang == JP, music = FALSE; memset(en, 0, sizeof en); memset(shots, 0, sizeof shots); nShots = 0; memset(tr, 0, sizeof tr); wipe(0);
    dlgS[0] = dlgS[1] = NULL; dlgF[0] = dlgF[1] = 15; dlgBox = 0; dlgShow = 2; for (const Page* q = p; q->side != 0xFF; q++) if (q->side & 0x30) dlgShow = 0;
    setTone(0); dlgFrame(); if (!jp) ovPlain(TRUE);
    dlgBox = ovFade; for (u16 i = 0; i < 3; i++) { ovPut(mesh[i], ovFade, 1); for (u16 k = 0; k < 12; k++) dlgFrame(); }
    dlgBox = 0x8000 | 1;                        // cadre noir plein, choisi pour la lecture ; l'original s'arrete a la troisieme trame
    for (; p->side != 0xFF; p++) {
        u16 b = p->side & 1; const char* s = p->s;
        if (p->side & 0x30) dlgFlash(p->side & 0x20);
        if ((p->side & 0x40) && mus) { mPlay(mus); music = TRUE; }
        for (u16 i = 0; i < 2; i++) { u8 f = i ? p->face >> 4 : p->face & 15; if (f == dlgF[i]) continue; dlgF[i] = f; if (f < 15) DMA_queueDma(DMA_VRAM, (void*)((i ? st0->bossFace : face_tiles + chr * 2560) + f * 512), (T_ENEMY + i * 64) * 32, 1024, 2); dlgFrame(); }
        while (*s) {                            // une replique plus longue que la boite continue a l'appui suivant
            if (jp && dlgS[!b] && !dlgB[!b]) dlgBlue(!b);
            dlgB[!b] = 1; dlgB[b] = 0; dlgN[b] = 0; dlgS[b] = s; u16 x = 0, y = 0, t = 0, w = 0;
            if (jp) { memset(jc, 0, sizeof jc); memset(jCol, 15, sizeof jCol); memset(ePix, 0x11, JD_W * 6 * 32); DMA_queueDma(DMA_VRAM, ePix, JD_T(b) * 32, JD_W * 6 * 16, 2); dlgFrame(); }
            while (TRUE) {
                bool fin = !*s || y == (jp ? 3 : 5);      // un signe par image (japonais : un toutes les deux), quatre fois plus vite touche tenue
                for (u16 k = fin ? 0 : jp ? (joy ? 2 : t & 1) : joy ? 4 : 1, q = 0; k--; q++) {
                    if (jp) { jc[y][x] = J_CODE(s) + 1; u32* d = ePix + q * 24; jDraw(d, y >> 1, x, 1, 0x11111111); DMA_queueDma(DMA_VRAM, d, (JD_T(b) + (y >> 1) * JD_W * 3 + x * 3) * 32, 48, 2); s++; }
                    s++; x++; dlgN[b]++; if (*s > 0 && *s < 32) { s++; x = 0; if (++y == (jp ? 3 : 5)) break; } if (!*s) break;
                }
                dlgFrame(); t++;
                if (fin && ((joy & ~joyOld & (BTN_SHOT | BUTTON_START | BTN_BOMB)) || ((joy & BTN_SLOW) && ++w > 10))) break;
            }
        }
    }
    dlgBox = 0; dlgF[0] = dlgF[1] = 15; dlgFrame(); if (!jp) ovPlain(FALSE);
    slotReset(); enemyTiles(); joyOld = joy; return music;
}
