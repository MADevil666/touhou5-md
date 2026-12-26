// Ecran des records : consultation (titre) et saisie du nom apres la partie. Inclus par main.c apres ending.h. Donnees : gen/hi.py.
#include "hi_data.h"
#define T_HI   TILE_USER_INDEX
#define T_HIG  (T_HI + N_HITILES)               // symboles : codes 1 a 7, puis "End" (8, 9) et "All" (10, 11)
#define T_HIS  (T_HIG + N_HIGLYPHS)             // nuage 0-3, eclaboussure 4-7 (4 tuiles chacun), boule 32-35, curseur 36
#define T_HIF  (T_HIS + 37)                      // cadre : 4 tuiles de trait, 2 de cote
#define T_HIR  (T_HIS + N_HISPR)                // trois lettres recopiees en rouge : niveau de la ligne saisie (2), lettre du curseur
#define HI_X 4                                  // tout est decale de 4 pixels, comme l'original (8 sur 640)
#define AL_X 3
#define AL_Y 21
#define AL_W 17
static const char alphabet[3 * AL_W + 1] = "ABCDEFGHIJKLMNOPQ" "RSTUVWXYZ.-\2\1!?\6\7" "0123456789*+#\4\5_\10";      // meme grille que TH05 ; fleches, espace, End en dernier
static u16 hEnt, hCurs; static bool hVue;       // place saisie (PLACES = aucune), curseur dans le nom ; hVue : consultation
static u16 rx(u16 c) { return c & 1 ? 20 : 0; }
static u16 ry(u16 c, u16 k) { return (c >> 1 ? 14 : 6) + k + (k != 0); }      // la premiere place est a part
static void hText(const char* s, u16 n, u16 pal, u16 x, u16 y) { for (; n--; s++) VDP_setTileMapXY(BG_A, TA(pal, 0x8000 | ((u8)*s < 32 ? T_HIG + *s - 1 : TILE_FONT_INDEX + *s - 32)), x++, y); }
static void hRed(u16 slot, char ch, u16 x, u16 y) {      // couleur 13 au lieu de 15 : acces direct au VDP
    u32 t[8]; VDP_setAutoInc(2); *(vu32*)VDP_CTRL_PORT = VDP_READ_VRAM_ADDR((u32)(((u8)ch < 32 ? T_HIG + ch - 1 : TILE_FONT_INDEX + ch - 32) * 32));
    for (u16 i = 0; i < 8; i++) { u32 v = *(vu32*)VDP_DATA_PORT; t[i] = v & ~((v >> 2) & 0x22222222); }
    VDP_loadTileData(t, T_HIR + slot, 1, CPU); VDP_setTileMapXY(BG_A, TA(2, 0x8000 | (T_HIR + slot)), x, y);
}
// Saisie : nom rouge sombre, chiffres et niveau rouge vif. Consultation : niveaux et premier nom en rouge. Le reste en violet
static void hPlace(u16 r, u16 c, u16 k) {
    const Place* p = &hi[r][c][k]; bool ent = c == chr && k == hEnt; u16 pal = ent ? 2 : 1, x = rx(c), y = ry(c, k); char n[12];
    hText(p->name, NAMELEN, hVue && !k ? 3 : pal, x, y); if (ent && hCurs < NAMELEN) hRed(2, p->name[hCurs], x + hCurs, y);
    uintToStr(p->score, n, 8); u16 l = strlen(n); for (u16 i = 0; i < l; i++) n[i] += 12 - '0'; hText(n + (l > 9 ? l - 9 : 0), min(l, 9), pal, x + 17 - min(l, 9), y);
    if (p->stage == ST_ALL) { n[0] = 10; n[1] = 11; l = 2; } else { n[0] = '0' + p->stage; l = 1; }
    if (ent) for (u16 i = 0; i < l; i++) hRed(i, n[i], x + 18 + i, y); else hText(n, l, hVue ? 3 : pal, x + 18, y);
}
static void hTable(u16 r, u16 fond) {
    VDP_clearPlane(BG_A, TRUE); const u16* m = hi_maps + fond * 1120; static u16 row[40];
    for (u16 y = 0; y < 28; y++) { for (u16 x = 0; x < 40; x++) row[x] = T_HI + *m++; DMA_doDma(DMA_VRAM, row, VR_B + y * 128, 40, 2); }
    for (u16 c = 0; c < 4; c++) for (u16 k = 0; k < PLACES; k++) hPlace(r, c, k);
}
// Chaque lettre part de l'alphabet dans une boule qui vole jusqu'au nom ; elle n'est inscrite qu'a l'arrivee
// Comme TH05 : depart au hasard, puis la boule tourne vers sa case en accelerant (st : 0 libre, 1 nuage, 2 vol, 3 eclaboussure ; 1/16 de pixel PC-98, deux pour un des notres)
typedef struct { u8 st, a, v; char ch; u16 f; s16 x, y, tx, ty; } Ball2; static Ball2 gb[NAMELEN];
static void balls2(Place* p, u16 k) {
    for (u16 i = 0; i < NAMELEN; i++) {
        Ball2* b = &gb[i]; if (!b->st) continue;
        if (b->st == 1) { eSpr((b->x >> 5) - 8, (b->y >> 5) - 8, SZ(2, 2), TA(3, T_HIS + (b->f >> 1) * 4)); if (++b->f >= 8) { b->st = 2; b->f = 0; } }
        else if (b->st == 2) {
            s16 vx, vy; vel(&vx, &vy, b->a, b->v); b->x += vx; b->y += vy;
            if (b->x < 128) { b->x = 128; b->a = 0x80 - b->a; } else if (b->x > 632 * 16) { b->x = 632 * 16; b->a = 0x80 - b->a; }
            if (b->y < 128) { b->y = 128; b->a = -b->a; } else if (b->y > 440 * 16) { b->y = 440 * 16; b->a = -b->a; }
            u8 to = angleTo(b->tx - b->x, b->ty - b->y), d = b->a - to, e = d & 0x80 ? -d : d; bool vite = e < 16;
            if (e <= 2) b->a = to; else { u8 t = vite ? 1 : e >> 4; b->a += d & 0x80 ? t : -t; }
            if (vite) { if (b->v < 128) b->v += 2; } else if (b->v > 8) b->v -= 2;
            eSpr((b->x >> 5) - 4, (b->y >> 5) - 4, 0, TA(3, T_HIS + 32 + ((b->f >> 2) & 3)));
            if ((abs(b->x - b->tx) < 64 && abs(b->y - b->ty) < 64) || ++b->f > 900) { b->st = 3; b->f = 0; p->name[i] = b->ch; hPlace(recRank(), chr, k); }
        } else { eSpr((b->tx >> 5) - 8, (b->ty >> 5) - 8, SZ(2, 2), TA(3, T_HIS + 16 + (b->f >> 2) * 4)); if (++b->f >= 16) b->st = 0; }
    }
}
static void hFrame(u16 k) {                     // cadre de la ligne et trait sous la lettre du curseur
    s16 x = rx(chr) * 8 + HI_X, y = ry(chr, k) * 8; u16 t = TA(3, T_HIF);
    for (u16 i = 0; i < 5; i++) { s16 u = x - 1 + (i < 4 ? i * 32 : 123); eSpr(u, y - 8, SZ(4, 1), t); eSpr(u, y + 8, SZ(4, 1), 0x1000 | t); }
    eSpr(x - 1, y - 1, SZ(1, 2), t + 4); eSpr(x + 146, y - 1, SZ(1, 2), 0x0800 | (t + 4)); eSpr(x + hCurs * 8, y, 0, t);
}
static void hFlush(void) {
    if (!spi) { vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; spi = 1; } else ((u16*)&vdpSpriteCache[spi - 1])[1] &= 0xFF00;
    DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, spi * 4, 2); seUpdate(); endFrame();
}
static void hKey(u16 c, u16 r) { char ch = alphabet[r * AL_W + c]; if (ch == 8) hText("\10\11", 2, 3, AL_X + c * 2, AL_Y + r * 2); else hText(&ch, 1, 3, AL_X + c * 2, AL_Y + r * 2); }
static void enterName(Place* p, u16 k) {
    u16 c = 0, r = 0, cur = 0, rep = 0; bool go = TRUE; hCurs = 0; hPlace(recRank(), chr, k); memset(gb, 0, sizeof gb);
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
            if ((pr & BUTTON_START) || ((pr & BTN_SHOT) && ch == 8)) {
                go = FALSE; seForce(SE_ITEM); for (u16 i = 0; i < NAMELEN; i++) { Ball2* b = &gb[i]; if (b->st == 1) b->st = 2; if (b->st == 2) { b->a = angleTo(b->tx - b->x, b->ty - b->y); b->v = 96; } }      // les lettres en vol filent droit
            }
            else if ((pr & (BTN_SLOW | BTN_BOMB)) || ch == 4) {        // efface la case du curseur puis recule
                p->name[cur] = ' '; gb[cur].st = 0; if (cur) cur--; gb[cur].st = 0; hCurs = cur; hPlace(recRank(), chr, k); seForce(SE_CLANK);
            } else {
                seForce(SE_ITEM);
                if (ch != 5) {
                    Ball2* b = &gb[cur]; b->st = 1; b->f = 0; b->ch = ch == '_' ? ' ' : ch; b->x = (AL_X * 8 + c * 16 + 4 + HI_X) << 5; b->y = (AL_Y * 8 + r * 16 + 4) << 5; b->a = random(); b->v = 64 + (random() & 63);
                    b->tx = ((rx(chr) + cur) * 8 + 4 + HI_X) << 5; b->ty = (ry(chr, k) * 8 + 4) << 5; if (cur == NAMELEN - 1) { c = AL_W - 1; r = 2; }
                }
                if (cur < NAMELEN - 1) { hCurs = ++cur; hPlace(recRank(), chr, k); }
            }
        }
        sp = vdpSpriteCache; spi = 0; bool fly = FALSE; balls2(p, k); for (u16 i = 0; i < NAMELEN; i++) fly |= gb[i].st;
        hFrame(k); if (go) { u16 t = TA(3, T_HIS + 36); s16 x = AL_X * 8 + c * 16 + HI_X, y = (AL_Y + r * 2) * 8; eSpr(x, y, 0, t); if (alphabet[r * AL_W + c] == 8) eSpr(x + 8, y, 0, t); }
        dbg[6] = cur; hFlush(); if (!go && !fly) return;
    }
}
static void regist(bool entry, bool clear) {    // entry : fin de partie ; sinon consultation, gauche/droite change de mode
    u16 r = recRank(), k = PLACES;
    if (entry) { if (!slowOn) k = hiInsert("........", clear ? ST_ALL : r == 4 ? 1 : stageN + 1); if (clear && !contN && (r == 4 || !startStage)) cleared[r][chr] = 1; }
    hEnt = k; hCurs = NAMELEN; hVue = !entry; XGM2_stop(); endScreen(FALSE); VDP_setHorizontalScroll(BG_A, HI_X); fontPlain = TRUE; castFont(); fontPlain = FALSE; seCur = seF = 0; vdpSpriteCache[0].y = 0; ((u16*)vdpSpriteCache)[1] = 0; DMA_queueDma(DMA_VRAM, vdpSpriteCache, VR_SP2, 4, 2);
    VDP_loadTileData(hi_tiles, T_HI, N_HITILES, DMA); VDP_loadTileData(hi_glyphs, T_HIG, N_HIGLYPHS, DMA); VDP_loadTileData(hi_spr, T_HIS, N_HISPR, DMA);
    memcpy(ePal, hi_pal, 32); ePal[16 + 15] = ePal[16 + 14] = 0x0808; ePal[16 + 1] = ePal[32 + 1] = 0x0CAE; ePal[32 + 15] = 0x000A; ePal[32 + 14] = ePal[32 + 13] = ePal[48 + 6] = 0x044E; ePal[48 + 15] = hVue ? 0x044E : E_WHITE; ePal[48 + 1] = hVue ? 0x0CAE : 0x0604; ePal[48 + 2] = 0x00A0; ePal[48 + 8] = 0x0C00; ePal[48 + 9] = 0x0EAA;
    if (k < PLACES || clear) hiSave();                   // deja garde sans nom si la console est eteinte pendant la saisie
    hTable(r, entry ? NRANK : r); if (entry && slowOn) { const char* s = tx(R_SLOW); jReset(T_HIR + 3, 0); eText(BG_A, s, 3, (40 - tlen(s)) >> 1, 23); }      // Slow Mode : score non enregistre, mais l'Extra s'ouvre quand meme, comme TH05
    mPlay(mus_name); lastV = vtimer; joyOld = joy = 0xFFFF; eFast = 0; dbg[7] = 0xF000 | k; eFade(FALSE, E_BLACK, 2);
    if (k < PLACES) { enterName(&hi[r][chr][k], k); hiSave(); }
    else while (TRUE) {
        u16 pr = joy & ~joyOld; if (pr & (BUTTON_START | BUTTON_A | BUTTON_B | BUTTON_C)) break;
        if (!entry && (pr & (BUTTON_LEFT | BUTTON_RIGHT))) { r = pr & BUTTON_RIGHT ? (r + 1) % NRANK : (r + NRANK - 1) % NRANK; eFade(TRUE, E_BLACK, 1); hTable(r, r); lastV = vtimer; eFade(FALSE, E_BLACK, 1); }
        endFrame();
    }
    bool suite = entry && !clear; dbg[7] = 0xF100; if (!suite) XGM2_fadeOutAndStop(30); eFade(TRUE, E_BLACK, 2); VDP_setHorizontalScroll(BG_A, 0); if (!suite) musicEnd(); joyOld = joy;      // partie perdue : la musique continue pendant le bilan
    screenInit(); dbg[7] = 0;
}
