// Intro ZUN Soft, ecran-titre, menu, options, choix du personnage et salle de musique : deroulement de OP.EXE. Inclus par main.c apres ending.h et regist.h. Donnees : gen/title.py.
#include "title_data.h"
#define T_LAB  (T_PIC + END_W * 28)             // libelles du menu : 12 tuiles chacun, recolores selon leur etat
#define T_CUR  (T_LAB + 20 * 12)
enum { L_START, L_EXTRA, L_HISCORE, L_MUSICROOM, L_OPTION, L_QUIT, L_RANK, L_PLAYER, L_BOMB, L_MUSIC, L_SE, L_EASY = 11, L_FM86 = 16, L_OFF = 18, L_FM = 20, L_RESET = 21, L_TURBO, L_SLOW, L_DIGIT = 25, L_LANG = 35 };
static void tSprites(void) {
    if (!spi) { vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; spi = 1; } else ((u16*)&vdpSpriteCache[spi - 1])[1] &= 0xFF00;
    dbg[2] = spi; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, spi * 4, 2); sp = vdpSpriteCache; spi = 0;
}
static void tMap(const u16* m, u16 t, u16 r0, u16 r1) { static u16 row[40]; for (u16 y = r0; y < r1; y++) { for (u16 x = 0; x < 40; x++) { u16 v = *m++; row[x] = (v & 0xE000) | ((v & 0x1FFF) + t); } DMA_doDma(DMA_VRAM, row, VR_B + y * 128, 40, 2); } }

// ------------------------------------------------------------------ ZUN Soft : etincelles qui eclatent sur le logo (170 pas de 2 images)
typedef struct { s16 x, y, vx, vy; u8 age, set, life; } Spark; static Spark fwk[96];
static void fireAdd(u16 x, u16 y, u16 n, u8 set) {
    for (Spark* p = fwk; p < fwk + 96 && n; p++) if (!p->life) { u8 a = rnd(); vel(&p->vx, &p->vy, a, 64 + random() % 224); p->x = x << 4; p->y = y << 4; p->age = 0; p->life = 40; p->set = set; n--; }
}
static void zunSoft(void) {
    static const struct { u8 f; u16 x, y; u8 n, set; } E[] = {{0, 180, 180, 20, 0}, {16, 460, 220, 20, 1}, {24, 220, 160, 20, 0}, {32, 380, 240, 20, 1}, {40, 200, 190, 20, 0}, {44, 340, 200, 20, 1}, {48, 280, 170, 20, 0}, {52, 380, 260, 20, 1}, {56, 200, 190, 20, 0}, {60, 440, 210, 20, 1}, {64, 320, 200, 40, 0}, {68, 320, 200, 40, 1}};
    XGM2_stop(); endScreen(FALSE); VDP_setEnable(TRUE); memset(fwk, 0, sizeof fwk); sp = vdpSpriteCache; spi = 0; tSprites();
    VDP_loadTileData(zun_tiles, T_PIC, N_ZUN, DMA); VDP_loadTileData(fire_tiles, T_LAB, N_FIRE, DMA); tMap(zun_map, T_PIC, 0, 28);
    memcpy(ePal, zun_pal, 96); for (u16 i = 16; i < 48; i++) eBuf[i] = ePal[i];
    for (u16 i = 48; i < 64; i++) ePal[i] = eBuf[i] = 0;
    plainFont(); eText(BG_A, "Megadrive Port : MADevil", 3, 8, 26);          // palette 3, en fondu avec le logo
    lastV = vtimer; seCur = seF = 0; mPlay(mus_logo); u16 k = 0, out = 0; dbg[7] = 0xA000; joyOld = joy = 0xFFFF;
    for (u16 f = 0; f < 170 && out < 9; f++) {
        for (u16 i = 0; i < 12; i++) if (E[i].f == f) fireAdd(E[i].x, E[i].y, E[i].n, E[i].set);
        for (u16 h = 0; h < 2; h++) {
            if (f >= 16 && !h) { u16 q = out ? 8 - out : min(8, (f - 16) >> 3); if (f > 150 && !out) q = (170 - f) * 8 / 20; if (q != k || out) { k = q; for (u16 i = 1; i < 16; i++) { u16 c = ePal[i]; eBuf[i] = (((c >> 9) * k >> 3) << 9) | ((((c >> 5) & 7) * k >> 3) << 5) | ((((c >> 1) & 7) * k >> 3) << 1); } eBuf[63] = k * 0x0111 & 0x0EEE; if (k == 8) eBuf[63] = E_WHITE; } }
            DMA_queueDma(DMA_CRAM, eBuf, 0, 64, 2);
            for (Spark* p = fwk; p < fwk + 96; p++) if (p->life) {      // immobiles 16 pas, puis elles s'ecartent
                if (!h) { p->age++; p->life--; if (p->age == 16) se(SE_BLAST); }
                if (p->age >= 16) { p->x += p->vx >> 1; p->y += p->vy >> 1; }
                u16 c = p->age >> 2; if (c > 9) c = 9; s16 x = p->x >> 5, y = (mul16(p->y, 143)) >> 12; u16 t = T_LAB + p->set * 50;
                if (c < 8) eSpr(x - 8, y - 8, SZ(2, 2), TA(1 + p->set, t + c * 4)); else eSpr(x - 12, y - 12, SZ(3, 3), TA(1 + p->set, t + 32 + (c - 8) * 9));
            }
            tSprites(); seUpdate(); endFrame(); if (!out && (joy & ~joyOld & (BUTTON_START | BUTTON_A | BUTTON_B | BUTTON_C))) out = 1;
        }
        if (out) out++;
    }
    XGM2_stop(); eTone(8, E_BLACK); endFrame();
}

// ------------------------------------------------------------------ images a trois palettes ; m : numero de tuile et palette de chaque case
static const u16* tCur;
static void tShow(const u16* m, u16 r0, u16 r1, u16 speed) {       // comme showPic, sur les rangees r0 a r1 ; tCur commence a la rangee 0
    static const u32 mask[5][4] = {{0, 0x0F0F0F0F, 0, 0x0000F0F0}, {0xF000F000, 0x000F000F, 0x00F000F0, 0x0F000F00}, {0xF0F0F0F0, 0x0F0F0F0F, 0xF0F0F0F0, 0x0F0F0F0F}, {0xFFF0FFF0, 0x0FFF0FFF, 0xF0FFF0FF, 0xFF0FFF0F}, {~0, ~0, ~0, ~0}}; static u16 att[4][40];
    for (u16 pass = speed ? 0 : 4; pass < 5; pass++) for (u16 r = r0; r < r1; r += 4) {
        u32* d = ePix; u16 rows = min(4, r1 - r), i = (r - r0) * 40, end = i + rows * 40; const u32* mk = mask[pass]; u16* q = att[0];
        for (; i < end; i++) {
            const u32* b = ti_tiles + ((u32)(m[i] & 0x1FFF) << 3); *q++ = (m[i] & 0xE000) | (pass < 2 ? 0x8000 : 0) | (T_PIC + r0 * 40 + i);
            if (pass == 4) { *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; *d++ = *b++; }
            else { const u32* a = tCur && r >= 19 && r < 28 ? ti_tiles + ((u32)(tCur[i - (19 - r0) * 40] & 0x1FFF) << 3) : ti_tiles; for (u16 y = 0; y < 8; y++) { u32 o = *a++; *d++ = o ^ ((o ^ *b++) & mk[y & 3]); } }
        }
        DMA_queueDma(DMA_VRAM, ePix, (T_PIC + r * 40) * 32, rows * 640, 2); if (pass == 0 || pass == 2 || !speed) for (u16 k = 0; k < rows; k++) DMA_queueDma(DMA_VRAM, att[k], VR_B + (r + k) * 128, 40, 2);
        endFrame();
    }
}
static void label(u16 slot, u16 id, u16 st1) {  // st1 : 0 normal, 1 choisi, 2 verrouille
    static u32 b[96]; const u32* s = menu_tiles + mulu(id, 96); u32 add = st1 * 0x33333333UL;
    for (u16 i = 0; i < 96; i++) { u32 v = *s++, m = (v | (v >> 1)) & 0x11111111; b[i] = v + (add & (m * 15)); }
    DMA_doDma(DMA_VRAM, b, (T_LAB + slot * 12) * 32, 192, 2);
}
static void lSpr(u16 slot, s16 x, s16 y) { eSpr(x, y, SZ(4, 2), 0x8000 | TA(3, T_LAB + slot * 12)); eSpr(x + 32, y, SZ(2, 2), 0x8000 | TA(3, T_LAB + slot * 12 + 8)); }
static void desc(const char* s) { VDP_clearTileMapRect(BG_A, 0, 27, 40, 1); jReset(T_CUR + 8, 0); eText(BG_A, s, 3, 39 - tlen(s), 27); }
static bool tKeep;                              // retour d'une demo : la musique du titre ne s'est pas arretee
static void tStart(bool anim) {                 // fond uni, la sphere roule jusqu'a sa place, puis l'image apparait en fondu
    if (!tKeep) XGM2_stop(); endScreen(FALSE); castFont(); sp = vdpSpriteCache; spi = 0; tSprites(); memcpy(ePal, ti_pal, 128); tCur = NULL; seCur = seF = 0;
    VDP_loadTileData(cur_tiles, T_CUR, 8, DMA); DMA_doVRamFill(T_PIC * 32, 1120 * 32, 0x11, 1); VDP_waitDMACompletion(); VDP_setAutoInc(2);
    for (u16 y = 0; y < 28; y++) VDP_fillTileMapRectInc(BG_B, 0x8000 | (T_PIC + y * 40), 0, y, 40, 1);
    VDP_setHilightShadow(TRUE); lastV = vtimer; joyOld = joy = 0xFFFF; ePal[0] = 0;      // cases sans priorite : luminosite de moitie ; sprites 14 et 15 de la palette 3 interdits
    if (anim) for (u16 k = 0; k < 8; k++) { u16 v = vtimer; tShow(ti_roll + k * 360, 19, 28, 0); tCur = ti_roll + k * 360; eTone(7 - k, E_BLACK); while ((u16)(vtimer - v) < 8) endFrame(); if (joy & ~joyOld & BTN_OK) break; }
    eTone(0, 0); if (!tKeep) mPlay(mus_title); tKeep = FALSE; if (anim) eWait(8); tShow(ti_map, 0, 28, anim); joyOld = joy;
}
static u16 mPitch = 2867;                      // interligne, 1/256 px
static u16 menu(const u8* row, u16 n, u16 cur, s16 y0, s16 xs) {        // dessine les lignes et le curseur : row = libelle, valeur (0xFF : aucune)
    sp = vdpSpriteCache; spi = 0; s16 yc = y0 + (mulu(cur, mPitch) >> 8), xe = xs + (row[cur * 2 + 1] == 0xFF ? 48 : 104);
    eSpr(xs - 10, yc, SZ(2, 2), 0x8000 | TA(3, T_CUR)); eSpr(xe - 6, yc, SZ(2, 2), 0x8000 | TA(3, T_CUR + 4));
    for (u16 i = 0; i < n; i++) { s16 y = y0 + (mulu(i, mPitch) >> 8); lSpr(i * 2, xs, y); if (row[i * 2 + 1] != 0xFF) lSpr(i * 2 + 1, xs + 56, y); }
    tSprites(); seUpdate(); endFrame(); random(); return joy & ~joyOld;
}
static u8 optLives = 3, optBombs = 3; static u16 optStage;
static void options(void) {
    u8 row[20] = {L_RANK, L_EASY, L_PLAYER, 0, L_BOMB, 0, L_MUSIC, 0, L_SE, 0, L_TURBO, 0xFF, L_START, 0, L_LANG, 0, L_RESET, 0xFF, L_QUIT, 0xFF}; u16 cur = 0, old = 0xFF; bool redo = TRUE;
    while (TRUE) {
        if (redo) {
            row[1] = L_EASY + optRank; row[3] = L_DIGIT + optLives; row[5] = L_DIGIT + optBombs; row[7] = optMus ? L_FM : L_OFF; row[9] = optSe ? L_FM : L_OFF; row[10] = optSlow ? L_SLOW : L_TURBO; row[13] = L_DIGIT + optStage + 1; row[15] = L_LANG + 1 + lang;
            for (u16 i = 0; i < 10; i++) { u16 s = i == cur; label(i * 2, row[i * 2], s); if (row[i * 2 + 1] != 0xFF) label(i * 2 + 1, row[i * 2 + 1], s); }
            if (cur != old) desc(tx(cur == 5 && optSlow ? O_SLOW : O_RANK + cur)); old = cur; redo = FALSE; lastV = vtimer;
        }
        mPitch = 2330; u16 pr = menu(row, 10, cur, 122, 122); mPitch = 2867;
        if (pr & BUTTON_DOWN) { cur = cur == 9 ? 0 : cur + 1; redo = TRUE; seForce(SE_SHOT); } if (pr & BUTTON_UP) { cur = cur ? cur - 1 : 9; redo = TRUE; seForce(SE_SHOT); }
        s16 d = pr & BUTTON_RIGHT ? 1 : pr & BUTTON_LEFT ? -1 : 0; bool ok = pr & BTN_OK;
        if (d || ok) switch (cur) {
            case 0: if (d) { optRank = (optRank + d) & 3; redo = TRUE; } break;
            case 1: if (d) { optLives += d; if (optLives > 6) optLives = 1; if (!optLives) optLives = 6; redo = TRUE; } break;
            case 2: if (d) { optBombs = (optBombs + d) & 3; redo = TRUE; } break;
            case 3: if (d) { optMus ^= 1; if (optMus) mPlay(mus_title); else XGM2_stop(); redo = TRUE; } break;
            case 4: if (d) { optSe ^= 1; redo = TRUE; } break;
            case 5: optSlow ^= 1; old = 0xFF; redo = TRUE; break;      // Turbo / Slow Mode
            case 6: if (d) { optStage = (optStage + EXTRA + d) % EXTRA; redo = TRUE; } break;
            case 7: if (d) { lang = (lang + N_LANG + d) % N_LANG; castFont(); langSave(); lastV = vtimer; old = 0xFF; redo = TRUE; } break;
            case 8: if (ok) { optLives = optBombs = 3; optStage = optSlow = 0; optRank = R_NORMAL; if (!optMus) { optMus = 1; mPlay(mus_title); } optSe = 1; redo = TRUE; seForce(SE_ITEM); } break;
            case 9: if (ok) return;
        }
        if (pr & BTN_NO) return;
    }
}
static void musicRoom(void);
static bool exOpen(u16 c) { return cleared[R_EASY][c] | cleared[R_NORMAL][c] | cleared[R_HARD][c] | cleared[R_LUNATIC][c] | cleared[4][c]; }      // Extra : jeu fini sans continue par ce personnage, a n'importe quel rang, comme TH05
static bool exAny(void) { return exOpen(0) || exOpen(1) || exOpen(2) || exOpen(3); }
static bool title(void) {                       // vrai : une partie commence (startStage choisi)
    static const u8 row[10] = {L_START, 0xFF, L_EXTRA, 0xFF, L_HISCORE, 0xFF, L_MUSICROOM, 0xFF, L_OPTION, 0xFF}; static u16 cur; u16 old = 0xFF, idle = 0; dbg[7] = 0xA100;
    while (TRUE) {
        if (old != cur) { for (u16 i = 0; i < 5; i++) if (old == 0xFF || i == cur || i == old) label(i * 2, row[i * 2], i == cur ? 1 : i == 1 && !exAny() ? 2 : 0); desc(tx(cur ? D_EXTRA + cur - 1 : D_G0 + optRank)); old = cur; lastV = vtimer; }
        u16 pr = menu(row, 5, cur, 137, 136);
        if (joy) idle = 0; else if (++idle >= (IS_PAL_SYSTEM ? 567 : 680)) {      // 640 images de PC-98 sans rien toucher (11 s) : demo
            eFade(TRUE, E_BLACK, 1); screenInit(); dbg[7] = 0; playDemo(); tKeep = TRUE; tStart(TRUE); idle = 0; old = 0xFF; dbg[7] = 0xA100; continue;
        }
        static const u16 code[8] = {BUTTON_UP, BUTTON_UP, BUTTON_DOWN, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_LEFT, BUTTON_RIGHT}; static u16 rang;
        u16 d4 = pr & BUTTON_DIR; bool fait = FALSE; if (d4) { rang = d4 == code[rang] ? rang + 1 : d4 != BUTTON_UP ? 0 : rang == 2 ? 2 : 1; if (rang == 8) { rang = 0; triche ^= 1; fait = TRUE; } } else if (pr) rang = 0;
        if (fait) { seForce(SE_EXTEND); desc(triche ? "Invincible ON" : "Invincible OFF"); lastV = vtimer; continue; }
        if (pr & BUTTON_DOWN) { cur = cur == 4 ? 0 : cur + 1; if (cur == 1 && !exAny()) cur++; seForce(SE_SHOT); } if (pr & BUTTON_UP) { cur = cur ? cur - 1 : 4; if (cur == 1 && !exAny()) cur--; seForce(SE_SHOT); }
        if (!(pr & BTN_OK)) continue;
        seForce(SE_ITEM);
        switch (cur) {
        case 0: startStage = optStage; return TRUE;
        case 1: startStage = EXTRA; return TRUE;
        case 2: startStage = 0; eFade(TRUE, E_BLACK, 1); regist(FALSE, FALSE); tStart(TRUE); break;
        case 3: musicRoom(); tStart(TRUE); break;
        case 4: options(); joyOld = joy; break;
        }
        old = 0xFF; dbg[7] = 0xA100;
    }
}
// ------------------------------------------------------------------ choix du personnage : quatre portraits, celui qui est choisi est souleve et eclaire
#define T_SBG T_PIC
#define T_SPIC (T_SBG + N_SELBG)
#define T_SHAD (T_SPIC + 672)
static void clearMark(u16 c) {                  // Cleared!! fondu dans les tuiles du portrait (pas de sprite de plus) : en bas a droite, a gauche pour Marisa dont le texte occupe la droite
    const u32 *pic = (lang == JP ? sel_picj : sel_pic) + c * 1344, *m = (lang == JP ? sel_clearj : sel_clear) + c * 192;
    for (u16 k = 0; k < 24; k++) {
        u16 ty = 9 + (k >> 3), i = (ty >> 2) * 56 + ((c == MARISA ? 0 : 6) + (k & 7)) * 4 + (ty & 3); const u32* a = pic + i * 8; u32 t[8];
        for (u16 y = 0; y < 8; y++) { u32 x = *m | (*m >> 2); x = (x | (x >> 1)) & 0x11111111; x = (x << 4) - x; t[y] = (a[y] & ~x) | *m++; }
        VDP_loadTileData(t, T_SPIC + c * 168 + i, 1, CPU);
    }
}
static bool selOk(u16 c) { return startStage != EXTRA || exOpen(c); }
static bool selectChara(void) {                 // faux : retour au menu
    static const s16 X[4] = {8, 136, 80, 200}, Y[4] = {27, 27, 125, 125}; bool res1 = TRUE;
    eFade(TRUE, E_BLACK, 1); endScreen(FALSE); sp = vdpSpriteCache; spi = 0; tSprites(); chr = REIMU; while (chr < 3 && !selOk(chr)) chr++;
    VDP_loadTileData(sel_tiles, T_SBG, N_SELBG, DMA); for (u16 c = 0; c < 4; c++) { bool ok = selOk(c); VDP_loadTileData(ok ? (lang == JP ? sel_picj : sel_pic) + c * 1344 : sel_lock + lang * 1344, T_SPIC + c * 168, 168, DMA); memcpy(ePal + c * 16, ok ? (lang == JP ? sel_palj : sel_pal) + c * 16 : sel_lockpal + lang * 16, 32); } for (u16 c = 0; c < 4; c++) if (cleared[recRank()][c]) clearMark(c); DMA_doVRamFill(T_SHAD * 32, 32, 0x11, 1); VDP_waitDMACompletion(); VDP_setAutoInc(2);
    tMap(sel_map, T_SBG, 0, 28); VDP_fillTileMapRect(BG_A, T_SHAD, 0, 0, 14, 11); dbg[7] = 0xA200; joyOld = joy = 0xFFFF; lastV = vtimer; VDP_setHilightShadow(TRUE);      // portraits non choisis : sprites sans priorite sur des cases sans priorite, donc affiches a la moitie de leur luminosite
    for (u16 t = 0; ; t++) {
        u16 pr = joy & ~joyOld; bool mv = FALSE;
        if (pr & (BUTTON_LEFT | BUTTON_RIGHT)) { chr ^= 1; mv = TRUE; } if (pr & (BUTTON_UP | BUTTON_DOWN)) { chr ^= 2; mv = TRUE; }
        if (mv) seForce(SE_SHOT);
        if (t > 8 && (pr & BTN_OK) && selOk(chr)) { seForce(SE_ITEM); break; }
        if (t > 8 && (pr & BTN_NO)) { res1 = FALSE; break; }
        VDP_setHorizontalScroll(BG_A, X[chr]); VDP_setVerticalScroll(BG_A, -(Y[chr] + 2));
        for (u16 q = 0; q < 4; q++) {
            u16 c = (chr + q) & 3; s16 x = X[c] - (q ? 0 : 4), y = Y[c] - (q ? 0 : 4); u16 pr0 = q ? 0 : 0x8000, a = pr0 | TA(c, T_SPIC + c * 168);
            for (u16 v = 0; v < 3; v++) { for (u16 h = 0; h < 3; h++, a += 16) eSpr(x + h * 32, y + v * 32, SZ(4, 4), a); eSpr(x + 96, y + v * 32, SZ(2, 4), a); a += 8; }
        }
        tSprites(); if (t <= 8) eTone(8 - t, E_BLACK); seUpdate(); endFrame(); random();
    }
    if (res1) XGM2_fadeOutAndStop(30);
    eFade(TRUE, E_BLACK, 2); if (res1) { musicEnd(); joyOld = joy; screenInit(); dbg[7] = 0; } return res1;
}
// ------------------------------------------------------------------ salle de musique
static void musicRoom(void) {
    static const u8* const M[23] = {mus_title, mus_stage, mus_sara, mus_stage2, mus_louise, mus_stage3, mus_alice, mus_stage4, mus_duo, mus_yuki, mus_mai, mus_stage5, mus_yumeko, mus_stage6, mus_shinki, mus_stage7, mus_exalice, mus_ed00, mus_ed01, mus_ed02, mus_cast, mus_staff, mus_name};
    static const char* const G[5] = {"1  Highly Responsive to Prayers", "2  Story of Eastern Wonderland", "3  Phantasmagoria of Dim.Dream", "4  Lotus Land Story", "5  Mystic Square"}; static const u8 nb[5] = {14, 18, 24, 28, 23};
    eFade(TRUE, E_BLACK, 1); XGM2_stop(); endScreen(FALSE); fontPlain = TRUE; castFont(); fontPlain = FALSE; sp = vdpSpriteCache; spi = 0; tSprites(); dbg[7] = 0xA300;
    VDP_loadTileData(mus_tiles, T_PIC, N_MUSBG, DMA); tMap(mus_map, T_PIC, 0, 28); memcpy(ePal, mus_pal, 64); ePal[32 + 15] = 0x0ECC; ePal[32 + 1] = 0x0404; ePal[48 + 15] = 0x04EE; ePal[48 + 1] = 0x0202;
    u16 g = 4, cur = 0, on = 0, top = 0; bool page = TRUE, liste = TRUE; lastV = vtimer; joyOld = joy = 0xFFFF; mForce(M[0]); bool noir = TRUE;
    while (TRUE) {                                  // gauche/droite : jeu ; 21 titres visibles
        #define OLDN(i) (g < 4 ? mus_old[lang == JP][musOld[g] - musOld[0] + (i)] : lang == JP ? mus_jp[i] : mus_title_name[i])
        if (page) { jReset(T_PIC + N_MUSBG, 0); VDP_clearTileMapRect(BG_A, 0, 0, 40, 28); eText(BG_A, "<", 3, 1, 0); eText(BG_A, ">", 3, 38, 0); eText(BG_A, lang == JP ? mus_game_jp[g] : G[g], 2, lang == JP ? 11 : (40 - strlen(G[g])) >> 1, 0); eText(BG_A, "B Play", 2, 0, 25); eText(BG_A, "A Quit", 2, 0, 26); liste = TRUE; page = FALSE; }
        if (liste) { liste = FALSE; for (u16 r = 0; r < 21; r++) { u16 i = top + r; VDP_clearTileMapRect(BG_A, 0, r + 2, 40, 1); if (i < nb[g]) { eText(BG_A, OLDN(i), i == on ? 3 : 2, 3, r + 2); if (i == cur) eText(BG_A, ">", 3, 1, r + 2); } } dbg[6] = g << 8 | on; }
        if (noir) { noir = FALSE; eFade(FALSE, E_BLACK, 1); }
        endFrame(); u16 pr = joy & ~joyOld, o = cur, n = nb[g];
        if (pr & BUTTON_DOWN) cur = cur == n - 1 ? 0 : cur + 1; if (pr & BUTTON_UP) cur = cur ? cur - 1 : n - 1;
        if (o != cur) { if (cur < top) top = cur; if (cur > top + 20) top = cur - 20; liste = TRUE; }
        if (pr & (BUTTON_LEFT | BUTTON_RIGHT)) { g = pr & BUTTON_LEFT ? (g ? g - 1 : 4) : (g == 4 ? 0 : g + 1); cur = top = 0; on = 0xFF; page = TRUE; }
        if (pr & BTN_OK) { on = cur; liste = TRUE; mForce(g < 4 ? musTab[musOld[g] + on] : M[on]); }
        if (pr & BTN_NO) break;
    }
    XGM2_stop(); eFade(TRUE, E_BLACK, 1);
}
