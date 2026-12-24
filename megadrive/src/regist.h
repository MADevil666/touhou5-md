// Ecran des records : consultation (titre) et saisie du nom apres la partie. Inclus par main.c apres ending.h. Donnees : gen/hi.py.
#include "hi_data.h"
#define T_HI   TILE_USER_INDEX
#define T_HIG  (T_HI + N_HITILES)               // symboles : codes 1 a 7, puis "End" (8, 9) et "All" (10, 11)
#define T_HIS  (T_HIG + N_HIGLYPHS)             // nuage 0-3, eclaboussure 4-7 (4 tuiles chacun), boule 32-35, curseur 36
#define AL_X 3
#define AL_Y 20
#define AL_W 17
static const char alphabet[3 * AL_W + 1] = "ABCDEFGHIJKLMNOPQ" "RSTUVWXYZ.-\2\1!?\6\7" "0123456789*+#\4\5_\10";      // meme grille que TH05 ; fleches, espace, End en dernier
static u16 rx(u16 c) { return c & 1 ? 20 : 0; }
static u16 ry(u16 c, u16 k) { return (c >> 1 ? 14 : 6) + k; }
static void hText(const char* s, u16 n, u16 pal, u16 x, u16 y) { for (; n--; s++) VDP_setTileMapXY(BG_A, TA(pal, 0x8000 | ((u8)*s < 32 ? T_HIG + *s - 1 : TILE_FONT_INDEX + *s - 32)), x++, y); }
static void hPlace(u16 r, u16 c, u16 k) {
    const Place* p = &hi[r][c][k]; u16 pal = k ? 1 : 2, x = rx(c), y = ry(c, k); char n[12];
    hText(p->name, NAMELEN, pal, x, y); uintToStr(p->score, n, 8); u16 l = strlen(n); hText(n + (l > 9 ? l - 9 : 0), min(l, 9), pal, x + 17 - min(l, 9), y);
    if (p->stage == ST_ALL) hText("\12\13", 2, pal, x + 18, y); else { n[0] = '0' + p->stage; hText(n, 1, pal, x + 18, y); }
}
static void hTable(u16 r) {
    VDP_clearPlane(BG_A, TRUE); const u16* m = hi_maps + r * 1120; static u16 row[40];
    for (u16 y = 0; y < 28; y++) { for (u16 x = 0; x < 40; x++) row[x] = T_HI + *m++; DMA_doDma(DMA_VRAM, row, VR_B + y * 128, 40, 2); }
    for (u16 c = 0; c < 4; c++) for (u16 k = 0; k < PLACES; k++) hPlace(r, c, k);
}
// Chaque lettre part de l'alphabet dans une boule qui vole jusqu'au nom ; elle n'est inscrite qu'a l'arrivee
typedef struct { u8 st, f; char ch; s16 x, y, vx, vy, tx, ty; } Ball2; static Ball2 gb[NAMELEN];      // st : 0 libre, 1 nuage, 2 vol, 3 eclaboussure ; 1/16 px
static void balls2(Place* p, u16 k) {
    for (u16 i = 0; i < NAMELEN; i++) {
        Ball2* b = &gb[i]; if (!b->st) continue;
        s16 x = b->x >> 4, y = b->y >> 4;
        if (b->st == 1) { eSpr(x - 8, y - 8, SZ(2, 2), TA(3, T_HIS + (b->f >> 1) * 4)); if (++b->f >= 8) { b->st = 2; b->f = 0; } }
        else if (b->st == 2) {
            s16 dx = b->tx - b->x, dy = b->ty - b->y; b->vx += (clamp(dx >> 3, -72, 72) - b->vx) >> 3; b->vy += (clamp(dy >> 3, -72, 72) - b->vy) >> 3; b->x += b->vx; b->y += b->vy;
            eSpr(x - 4, y - 4, 0, TA(3, T_HIS + 32 + ((b->f++ >> 2) & 3)));
            if ((abs(dx) < 48 && abs(dy) < 48) || b->f > 200) { b->st = 3; b->f = 0; p->name[i] = b->ch; hPlace(recRank(), chr, k); }
        } else { eSpr((b->tx >> 4) - 8, (b->ty >> 4) - 8, SZ(2, 2), TA(3, T_HIS + 16 + (b->f >> 2) * 4)); if (++b->f >= 16) b->st = 0; }
    }
}
static void hFlush(void) {
    if (!spi) { vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; spi = 1; } else ((u16*)&vdpSpriteCache[spi - 1])[1] &= 0xFF00;
    DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, spi * 4, 2); seUpdate(); endFrame();
}
static void hKey(u16 c, u16 r) { char ch = alphabet[r * AL_W + c]; if (ch == 8) hText("\10\11", 2, 3, AL_X + c * 2, AL_Y + r * 2); else hText(&ch, 1, 3, AL_X + c * 2, AL_Y + r * 2); }
static void enterName(Place* p, u16 k) {
    u16 c = 0, r = 0, cur = 0, rep = 0; bool go = TRUE; memset(gb, 0, sizeof gb);
    for (u16 j = 0; j < 3; j++) for (u16 i = 0; i < AL_W; i++) hKey(i, j);
    while (TRUE) {
        u16 pr = joy & ~joyOld, dir = joy & (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT);
        if (!dir) rep = 0; else if (dir != (joyOld & 15)) rep = 1; else rep++;
        if (go && (rep == 1 || (rep > 30 && (rep & 1)))) {
            if (dir & BUTTON_UP) r = r ? r - 1 : 2; if (dir & BUTTON_DOWN) r = r < 2 ? r + 1 : 0;
            if (dir & BUTTON_LEFT) c = c ? c - 1 : AL_W - 1; if (dir & BUTTON_RIGHT) c = c < AL_W - 1 ? c + 1 : 0;
            seForce(SE_SHOT);
        }
        if (go && (pr & (BUTTON_A | BUTTON_B | BUTTON_C | BUTTON_START))) {
            char ch = alphabet[r * AL_W + c];
            if ((pr & BUTTON_START) || ((pr & BTN_SHOT) && ch == 8)) { go = FALSE; seForce(SE_ITEM); }
            else if ((pr & (BTN_SLOW | BTN_BOMB)) || ch == 4) {        // efface la case du curseur puis recule
                p->name[cur] = ' '; gb[cur].st = 0; if (cur) cur--; gb[cur].st = 0; hPlace(recRank(), chr, k); seForce(SE_CLANK);
            } else {
                seForce(SE_ITEM);
                if (ch != 5) {
                    Ball2* b = &gb[cur]; b->st = 1; b->f = 0; b->ch = ch == '_' ? ' ' : ch; b->x = (AL_X * 8 + c * 16 + 4) << 4; b->y = (AL_Y * 8 + r * 16 + 4) << 4; vel(&b->vx, &b->vy, random(), 32 + (random() & 31));
                    b->tx = ((rx(chr) + cur) * 8 + 4) << 4; b->ty = (ry(chr, k) * 8 + 4) << 4; if (cur == NAMELEN - 1) { c = AL_W - 1; r = 2; }
                }
                if (cur < NAMELEN - 1) cur++;
            }
        }
        sp = vdpSpriteCache; spi = 0; bool fly = FALSE; balls2(p, k); for (u16 i = 0; i < NAMELEN; i++) fly |= gb[i].st;
        if (go) { u16 t = TA(3, T_HIS + 36); eSpr(AL_X * 8 + c * 16, AL_Y * 8 + r * 16, 0, t); if (alphabet[r * AL_W + c] == 8) eSpr(AL_X * 8 + c * 16 + 8, AL_Y * 8 + r * 16, 0, t); eSpr((rx(chr) + cur) * 8, ry(chr, k) * 8, 0, t); }
        dbg[6] = cur; hFlush(); if (!go && !fly) return;
    }
}
static void regist(bool entry, bool clear) {    // entry : fin de partie ; sinon consultation, gauche/droite change de mode
    u16 r = recRank(), k = PLACES;
    if (entry) { if (!slowOn) k = hiInsert("........", clear ? ST_ALL : r == 4 ? 1 : stageN + 1); if (clear && !contN && (r == 4 || !startStage)) cleared[r][chr] = 1; }
    XGM2_stop(); endScreen(FALSE); fontPlain = TRUE; castFont(); fontPlain = FALSE; seCur = seF = 0; vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    VDP_loadTileData(hi_tiles, T_HI, N_HITILES, DMA); VDP_loadTileData(hi_glyphs, T_HIG, N_HIGLYPHS, DMA); VDP_loadTileData(hi_spr, T_HIS, N_HISPR, DMA);
    memcpy(ePal, hi_pal, 32); ePal[16 + 15] = 0x0806; ePal[16 + 1] = 0x0ECE; ePal[32 + 15] = 0x000C; ePal[32 + 1] = 0x0EEE; ePal[48 + 15] = E_WHITE; ePal[48 + 1] = 0x0604; ePal[48 + 2] = 0x00A0; ePal[48 + 8] = 0x0C00; ePal[48 + 9] = 0x0EAA;
    if (k < PLACES || clear) hiSave();                   // deja garde sans nom si la console est eteinte pendant la saisie
    hTable(r); if (entry && slowOn) { const char* s = tx(R_SLOW); jReset(T_HIS + N_HISPR, 0); eText(BG_A, s, 3, (40 - tlen(s)) >> 1, 23); }      // Slow Mode : score non enregistre, mais l'Extra s'ouvre quand meme, comme TH05
    mPlay(mus_name); lastV = vtimer; joyOld = joy = 0xFFFF; eFast = 0; dbg[7] = 0xF000 | k; eFade(FALSE, E_BLACK, 2);
    if (k < PLACES) { enterName(&hi[r][chr][k], k); hiSave(); }
    else while (TRUE) {
        u16 pr = joy & ~joyOld; if (pr & (BUTTON_START | BUTTON_A | BUTTON_B | BUTTON_C)) break;
        if (!entry && (pr & (BUTTON_LEFT | BUTTON_RIGHT))) { r = pr & BUTTON_RIGHT ? (r + 1) % NRANK : (r + NRANK - 1) % NRANK; eFade(TRUE, E_BLACK, 1); hTable(r); lastV = vtimer; eFade(FALSE, E_BLACK, 1); }
        endFrame();
    }
    bool suite = entry && !clear; dbg[7] = 0xF100; if (!suite) XGM2_fadeOutAndStop(30); eFade(TRUE, E_BLACK, 2); if (!suite) musicEnd(); joyOld = joy;      // partie perdue : la musique continue pendant le bilan
    screenInit(); dbg[7] = 0;
}
