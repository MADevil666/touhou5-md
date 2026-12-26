// Objets, points affiches, messages et effacement des boulettes : regles de TH05 (items_add, items_update, pointnums, overlay). Inclus par main.c.
// Positions des objets en 1/16 px PC-98 ; scores en dizaines, comme l'original (le dernier chiffre affiche est toujours un zero ajoute).
#define PTS(u) (score += (u32)(u) * 10)
static u16 pull, overflow; static s16 missT, lockT;             // clearT : images pendant lesquelles toute boulette disparait ; pull : objets attires
// ------------------------------------------------------------------ difficulte dynamique (Easy 16 a 32, Normal 24 a 40, Hard 44 a 54, Lunatic 48 a 58, Extra 32 a 36)
static u16 pfItems;
static void perf(s16 d) { s16 v = playperf + d, lo = stageN == EXTRA ? 32 : RK(16, 24, 44, 48), hi = stageN == EXTRA ? 36 : RK(32, 40, 54, 58); playperf = v < lo ? lo : v > hi ? hi : v; }
// ------------------------------------------------------------------ messages qui entrent par la droite
static char popS[20]; static u8 popN, popF; static u32 popV;
static void popup(const char* s, u32 v) { if (popF && popF < 64) return; popN = strlen(s); memcpy(popS, s, popN + 1); popV = v; popF = 1; }
// ------------------------------------------------------------------ valeurs affichees (deux chiffres par tuile, dans le plan des boulettes)
#define NPN 56
typedef struct { u8 t, n, yel; s16 x, y; u8 d[3]; } Pnum; static Pnum pn[NPN]; static u8 pnI; static u16 pnK;      // pnK valeurs vivantes, juste avant pnI : elles durent toutes 36 images
static void points10(s16 X, s16 Y, u16 v, bool yel) {          // v en dizaines
    Pnum* p = &pn[pnI]; if (++pnI >= NPN) pnI = 0; if (!p->t) pnK++;
    u16 q = v / 10; u8 b[3]; u16 n = 0; b[n++] = (v - q * 10) * 10; while (q) { u16 h = q / 100; b[n++] = q - h * 100; q = h; }
    p->n = n; if (n > 1 && b[n - 1] < 10) p->d[0] = 100 + b[n - 1]; else p->d[0] = b[n - 1];
    for (u16 i = 1; i < n; i++) p->d[i] = b[n - 1 - i];
    p->t = 36; p->yel = yel; p->x = PX(X) - n * 4 + 4; p->y = PX(Y);
}
static void pnDraw(void) {
    static const u8 UP[12] = {0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 3};        // k * 7 / 24
    if (!pnK) return;
    const u16 w = pnK > pnI ? pnK - pnI : 0; Pnum *p = w ? pn : pn + pnI - pnK, *z = pn + pnI;     // meme ordre qu'un parcours complet : [0, pnI[ puis la fin du tableau
    for (u16 half = 0; half < 2; half++, p = pn + NPN - w, z = pn + NPN) for (; p < z; p++) if (p->t) {
        if (p->t == 1) pnK--;
        u16 a = 36 - p->t--; s16 r = (p->y - (a < 24 ? 0 : UP[a - 24])) >> 3, c = p->x >> 3; if ((u16)r >= 28) continue;
        u16* m = MAPROW0 + (r + 1) * 32 + c, at = p->yel ? 0xA000 : 0xC000;      // couleur 12 : jaune dans la palette 1, blanche dans la 2, contour noir
        for (u16 i = 0; i < p->n; i++, c++, m++) if ((u16)c < 28 && !*m) *m = at + T_NUM + p->d[i];
    }
}
static void bonusUnits(u16 n, u16 unit, s16 X, s16 Y) {        // n nombres jaunes autour du boss
    PTS(mulu(n, unit)); if (n > 40) n = 40;
    while (n--) { s16 x = X - SP(64) + (random() & 2047); points10(clamp(x, 0, SP(384)), Y - SP(64) + (random() & 2047), unit, TRUE); }
}
static void splashAdd(s16 X, s16 Y);             // explosion.h
// ------------------------------------------------------------------ objets
static void drop(s16 X, s16 Y, u8 type) {
    if (pull && (type < I_BIGPOWER)) type = I_POWER;
    for (Item* i = items; i < items + NI; i++) if (!i->on) { *i = (Item){X, Y, 0, -SP(3), type, 1}; splashAdd(X, Y); if (i - items >= itHi) itHi = i - items + 1; res.spawned++; return; }
}
static u8 dropN;                                // tire au hasard au debut de chaque niveau
static void dropNext(s16 X, s16 Y) {            // un ennemi sur deux, selon la table ENEMY_DROPS ; toujours P pendant une bombe
    static const u8 tab[8] = {0xB2, 0x8E, 0x9A, 0x84, 0xCA, 0x32, 0x69, 0x8A};     // bit a 1 = puissance
    if (pull) { drop(X, Y, I_POWER); return; }
    if (++dropN & 1) return;
    u8 k = (dropN >> 1) & 63; drop(X, Y, k == 63 ? I_BIGPOWER : (tab[k >> 3] << (k & 7)) & 0x80 ? I_POWER : I_POINT);
}
static void missDrops(void) {                   // cinq objets projetes a la mort ; pleine puissance si c'etait la derniere vie
    static const s8 V[3][2][5] = {{{-48, -56, -64, -72, -80}, {0, 12, 24, 36, 48}}, {{-48, -56, -64, -56, -48}, {-24, -12, 0, 12, 24}}, {{-48, -56, -64, -72, -80}, {0, -12, -24, -36, -48}}};
    u16 big = random() % 5, f = px < 75 ? 0 : px <= 149 ? 1 : 2, k = 0; s16 X = mul16(px, 7022) >> 8, Y = mul16(py, 7022) >> 8;
    for (Item* i = items; i < items + NI && k < 5; i++) if (!i->on) { *i = (Item){X, Y, V[f][1][k], V[f][0][k], !lives ? I_FULLPOWER : k == big ? I_BIGPOWER : random() & 8 ? I_POINT : I_POWER, 1}; if (i - items >= itHi) itHi = i - items + 1; res.spawned++; k++; }
}
static void clearSoon(void) { if (clearT < 20) clearT = 20; }
static void wipe(u16 units) { decN = 0; if (units) decStart(); PTS(mulu(NBUL, units)); ctx.count = 0; ny = 0; fogClear(); dartsEnd(); }
static void clearBullets(void) { wipe(100); clearSoon(); }      // chaque boulette vaut 1000
static void zap(bool pts) {                     // boss vaincu : valeur croissante par boulette, 12800 au plus ; Extra : une boulette sur quatre devient un point
    fogFlush(); u16 v = 1, st1 = 1, n = 0; u32 sum = 0;
    for (u16 l = 0; l < 2; l++) { const Bullet* b = l ? young : bullets; for (u16 c = l ? ny : ctx.count; c--; b++, n++) {
        sum += v; if (n < 48 || (pts && !(n & 3))) { s16 X = mul16(b->x >> 6, 7022) >> 8, Y = mul16(b->y >> 6, 7022) >> 8; if (n < 48) points10(X, Y, v, FALSE); if (pts && !(n & 3)) drop(X, Y, I_POINT); }
        v += st1; st1 += 3; { u16 mx = stageN == EXTRA ? 1600 : RK(960, 1280, 1280, 1280); if (v > mx) v = mx; } if (st1 > 2000) st1 = 2000; } }
    if (sum) { PTS(sum); popup("Bonus", sum * 10); }
    wipe(0); if (clearT < 4) clearT = 4;
}
static void addDream(s16 v) {
    s16 d = dream + v; d = clamp(d, 1, DREAM_MAX);
    if (d == DREAM_MAX && dream < DREAM_MAX) { popup("Dream Bonus Max!!", 0); clearSoon(); } dream = d;
}
static void extend(void) { if (lives < 98) lives++; popup("Extend!!", 0); se(SE_EXTEND); }
static u16 overBonus(void) { u16 o = overflow; return !o ? 1 : o <= 10 ? o : o <= 19 ? (o - 9) * 10 : o < 39 ? (o - 17) * 50 : o == 39 ? 1100 : o == 40 ? 1200 : o == 41 ? 1250 : 1280; }     // table POWER_OVERFLOW_BONUS
static void fullPower(void) { power = POWER_MAX; popup("Full Power Up!!", 0); clearSoon(); }
static void collect(Item* i) {
    u16 v = 100; bool yel = FALSE; res.got++;
    switch (i->type) {
    case I_POWER:
        if (power < POWER_MAX) { v = 1; if (++power == POWER_MAX) fullPower(); }
        else { if (++overflow >= 42) { overflow = 42; yel = TRUE; if (!pull) addDream(1); } v = overBonus(); }
        break;
    case I_BIGPOWER:
        if (power < POWER_MAX) { v = 1; power += 10; if (power >= POWER_MAX) fullPower(); }
        else { overflow += 5; if (overflow >= 42) { overflow = 42; v = 2560; yel = TRUE; } else v = overBonus(); }
        break;
    case I_POINT: {                             // au-dessus de la ligne : valeur maximale ; la ligne descend quand la jauge de reve monte
        s16 d = dream >= DREAM_MAX ? 0 : i->y - dream * 24 - 896; v = dream >= DREAM_MAX ? (stageN == EXTRA ? 40000 : RK(6000, 10000, 15000, 20000)) : 5120;
        if (d <= 0) { pfItems++; if (!pull) addDream(6 - i->y / 1024); res.ptsMax++; yel = TRUE; } else v = 2800 - (d >> 1);
        pfItems++; res.pts++; if (++points % 100 == 0) { perf(4); extend(); clearSoon(); }
        break; }
    case I_DREAM: if (dream >= DREAM_MAX) { v = 12800; yel = TRUE; } else { v = 1; addDream(DREAM_MAX); } pfItems += pull ? 4 : 2; break;
    case I_BOMB: if (bombs < 99) bombs++; break;
    case I_1UP: perf(3); extend(); break;
    case I_FULLPOWER: fullPower();
    }
    PTS(v); points10(i->x, i->y, v, yel); if (pfItems >= 32) { pfItems -= 32; perf(1); }
    se(SE_ITEM); i->on = 0;
}
static void itemsUpdate(void) {
    s16 X = mul16(px, 7022) >> 8, Y = mul16(py, 7022) >> 8;
    while (itHi && !items[itHi - 1].on) itHi--;
    for (Item *i = items, *const iE = items + itHi; i < iE; i++) if (i->on) {
        if (pull) { vel(&i->vx, &i->vy, angleTo(X - i->x, Y - i->y), SP(10)); i->on = 2; } else if (i->on == 2) { i->vx = i->vy = 0; i->on = 1; }
        i->x += i->vx; i->y += i->vy;
        if (i->x <= -SP(8) || i->x >= SP(392) || i->y >= SP(376)) {      // perdu
            i->on = 0; if (i->type == I_POINT) { if (dream > 1 && dream < DREAM_MAX) dream--; } else if (i->type == I_BOMB) perf(-2); else if (i->type == I_1UP) perf(-4);
            continue;
        }
        if (i->y < -SP(8)) i->y = -SP(8);
        if (i->vy >= 0 && !pull) i->vx = 0;
        if (!missT && (u16)(X + SP(24) - i->x) <= SP(48) && (u16)(Y + SP(24) - i->y) <= SP(38)) { collect(i); continue; }
        i->vy++;
    }
}
