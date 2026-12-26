// Records : 5 places par personnage et par mode (quatre rangs et Extra), gardees en SRAM. Meme insertion que TH05 (GENSOU.SCR). Inclus par main.c ; ecrans dans regist.h.
#define PLACES 5
#define NAMELEN 8
#define ST_ALL 9                                // "All" : jeu termine
typedef struct { char name[NAMELEN]; u32 score; u8 stage; } Place;
#define NRANK 5                                 // Easy, Normal, Hard, Lunatic, Extra
static Place hi[NRANK][4][PLACES]; static u8 cleared[NRANK][4];
#define SAVE_LEN (4 + NRANK * 4 * PLACES * (NAMELEN + 5) + NRANK * 4 + 2)
#define OLD_LEN (4 + 2 * 4 * PLACES * (NAMELEN + 5) + 8 + 2)       // ancienne sauvegarde "MD51" : Normal et Extra seulement      // signature, places, modes finis, somme
#define SAVE_COPY 0x800                         // deuxieme exemplaire : une coupure pendant l'ecriture n'en abime qu'un
volatile u16 saveState;                                  // lu par les tests : 1 = relu, 2 = recree
static void sram(u32 off, u8* b, u16 n, bool wr) {     // la ROM depasse 2 Mo et la SRAM recouvre sa fin : Z80 (musique) et interruptions arretes pendant l'acces
    hard(); SYS_disableInts(); bool had = Z80_getAndRequestBus(TRUE);
    if (wr) { SRAM_enable(); for (u16 i = 0; i < n; i++) SRAM_writeByte(off + i, b[i]); } else { SRAM_enableRO(); for (u16 i = 0; i < n; i++) b[i] = SRAM_readByte(off + i); }
    SRAM_disable(); if (!had) Z80_releaseBus(); SYS_enableInts();
}
static u8 saveBuf[SAVE_LEN] __attribute__((aligned(4)));
static u16 saveSum(const u8* b, u16 n) { u16 s = 0x5A17; for (u16 i = 0; i < n - 2; i++) s = ((s << 1) | (s >> 15)) + b[i]; return s; }

static void hiSave(void) {
    u8* b = saveBuf; memcpy(b, "MD52", 4); b += 4;
    for (Place* p = hi[0][0]; p < hi[0][0] + NRANK * 4 * PLACES; p++) { memcpy(b, p->name, NAMELEN); b += NAMELEN; *b++ = p->score >> 24; *b++ = p->score >> 16; *b++ = p->score >> 8; *b++ = p->score; *b++ = p->stage; }
    memcpy(b, cleared, sizeof cleared); b += sizeof cleared; u16 s = saveSum(saveBuf, SAVE_LEN); *b++ = s >> 8; *b = s;
    sram(0, saveBuf, SAVE_LEN, TRUE); sram(SAVE_COPY, saveBuf, SAVE_LEN, TRUE);
}
#define SAVE_LANG 0x1000                         // langue choisie : "LG", numero, complement
static void langSave(void) { u8 b[4] = {'L', 'G', lang, ~lang}; sram(SAVE_LANG, b, 4, TRUE); }
static void langLoad(void) { u8 b[4]; sram(SAVE_LANG, b, 4, FALSE); if (b[0] == 'L' && b[1] == 'G' && b[2] < N_LANG && (b[2] ^ b[3]) == 0xFF) lang = b[2]; }
static const u8* placesGet(const u8* b, u16 r) {        // un rang : 4 personnages x 5 places
    for (Place* p = hi[r][0]; p < hi[r][0] + 4 * PLACES; p++) { memcpy(p->name, b, NAMELEN); b += NAMELEN; p->score = ((u32)b[0] << 24) | ((u32)b[1] << 16) | (b[2] << 8) | b[3]; p->stage = b[4]; b += 5; }
    return b;
}
static bool saveOk(u32 sig, u16 n) { u16 s = saveSum(saveBuf, n); return *(const u32*)saveBuf == sig && saveBuf[n - 2] == (s >> 8) && saveBuf[n - 1] == (s & 255); }
static void hiLoad(void) {
    static const u32 d[PLACES] = {1000000, 800000, 600000, 400000, 200000};       // table de depart de TH05
    for (u16 r = 0; r < NRANK; r++) for (u16 c = 0; c < 4; c++) for (u16 i = 0; i < PLACES; i++) { Place* p = &hi[r][c][i]; memcpy(p->name, "........", NAMELEN); p->score = d[i]; p->stage = r == 4 ? 1 : 6 - i; }
    memset(cleared, 0, sizeof cleared);
    for (u16 k = 0; k < 2; k++) {
        sram(k * SAVE_COPY, saveBuf, SAVE_LEN, FALSE);
        if (saveOk(0x4D443532, SAVE_LEN)) { const u8* b = saveBuf + 4; for (u16 r = 0; r < NRANK; r++) b = placesGet(b, r); memcpy(cleared, b, sizeof cleared); saveState = 1; if (k) hiSave(); return; }
        if (saveOk(0x4D443531, OLD_LEN)) { const u8* b = placesGet(placesGet(saveBuf + 4, R_NORMAL), 4); memcpy(cleared[R_NORMAL], b, 4); memcpy(cleared[4], b + 4, 4); saveState = 1; hiSave(); return; }      // records deja faits : conserves
    }
    saveState = 2; hiSave();
}
static u16 hiInsert(const char* name, u8 stage) {     // place obtenue, PLACES = aucune ; a egalite, le nouveau passe devant
    Place* t = hi[recRank()][chr]; u16 k = PLACES; while (k && score >= t[k - 1].score) k--;
    if (k == PLACES) return k;
    for (u16 i = PLACES - 1; i > k; i--) t[i] = t[i - 1];
    memcpy(t[k].name, name, NAMELEN); t[k].score = score; t[k].stage = stage; return k;
}
static u32 hiTop; static u16 recNew;                    // record a battre

// ------------------------------------------------------------------ bonus de fin de niveau : bareme de TH05, textes du patch anglais
static u16 blM[12][30]; static u8 blY[12], blC[12], blW[12], blN;      // blM : texte, puis cases du plan pour une ligne en couleur (bonusInk) ; blC : couleur de blW colonnes (TX_CYAN, TX_RED, TX_GREEN)
#define bl ((char (*)[60])blM)
enum { INK_CYAN = 2, INK_RED, INK_GREEN };      // couleurs de la palette 3, libre pendant le bonus
static u16 miss0, bombs0;          // miss0, bombs0 : totaux a la fin du niveau precedent
static void bLine(u16 y, u16 id, u32 v, u8 num, u8 ink) {        // num : 0 texte seul, 1 nombre cale a droite, 2 texte centre
    const char* s = tx(id); char* d = bl[blN]; blY[blN++] = y; char n[12]; n[0] = 0; if (num == 1) uintToStr(v, n, 1); s16 w = tlen(s), x = num == 2 ? (28 - w) >> 1 : 1, r = (num == 1 ? 27 : 28) - x - w - strlen(n);
    blC[blN - 1] = ink; blW[blN - 1] = num == 1 ? x + w : 28; while (x--) *d++ = ' '; while (*s) *d++ = *s++; while (r-- > 0) *d++ = ' '; strcpy(d, n);
}
static void stageBonus(u16 n, u16 pts, u16 grz, bool beaten) {        // valeurs en dizaines, comme l'original
    bool all = n + 1 >= EXTRA, noMiss = res.miss == miss0, noBomb = res.bombs == bombs0 && noMiss; miss0 = res.miss; bombs0 = res.bombs; blN = 0;
    u32 p, v; bLine(4, all ? B_ALLT : B_CLR, 0, 2, 0); u16 y = all ? 8 : 10;
    if (all) bLine(6, B_ALL, (p = 1000) * 10, TRUE, 0); else bLine(8, B_STG, (p = 100 + n * 100) * 10, TRUE, 0);
    v = dream * 10; p += v; bLine(y, B_DREAM, v * 10, TRUE, 0);
    v = mulu(grz, 5); p += v; bLine(y + 2, B_GRZ, v * 10, TRUE, 0);
    if (all) { v = lives * 1000; p += v; bLine(12, B_PLY, v * 10, TRUE, 0); }
    p *= pts; bLine(14, B_PTS, pts, TRUE, 0);
    v = all ? 50000 : 10000 + mulu(n, 5000);
    if (noMiss) { p += v; bLine(16, B_NM, v * 10, TRUE, INK_CYAN); }
    if (noBomb) { p += v; bLine(17, B_NB, v * 10, TRUE, INK_CYAN); }
    if (all) { v = mulu(points, 250); p += v; bLine(18, B_PTT, v * 10, TRUE, INK_CYAN); }
    if (!all) perf(p >= 1200000 ? 4 : p >= 800000 ? 2 : p >= 500000 ? 1 : p <= 100000 ? -2 : p <= 200000 ? -1 : 0);      // avant les multiplicateurs
    if (!beaten) { p = 0; bLine(20, B_TMO, 0, 0, INK_RED); }
    else {
        if (!ex6 && optLives > 3) { p = p * (optLives == 4 ? 7 : optLives == 5 ? 5 : 3) / 10; if (all) blN--; bLine(18, B_L4 + optLives - 4, 0, 0, INK_RED); }      // vies de depart au-dessus de trois
        if (contN) { p = p * (10 - 2 * contN) / 10; bLine(19, B_C1 + contN - 1, 0, 0, INK_RED); }
        if (n != EXTRA) { p = p * RK(5, 10, 12, 14) / 10; bLine(20, B_Q0 + rank, 0, 0, rank ? INK_GREEN : INK_RED); }
    }
    bLine(21, B_TOT, p * 10, TRUE, 0); score += p * 10;
}
