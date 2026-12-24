// Niveau Extra (inclus par main.c) : la theiere volante, puis Alice et son grimoire. Memes phases, points de vie et motifs que TH05.
// ------------------------------------------------------------------ tirs a mouvement special
#define CLF 0x10                                // nuage d'apparition vers l'avant, ou en arriere
#define CLB 0x20
static void ringK(s16 x, s16 y, u8 a, u8 n, u8 da, u8 v, s8 turn, u16 kind, u8 mode) {   // n boulettes espacees de da (0 = cercle complet)
    if (clearT) { if (clearT > 16) score += mulu(n, 100); return; }      // comme shotCleared
    s16 bx = T106(x) + FX(4), by = T106(y) + FX(4); if ((u16)bx >= FX(232) || (u16)by >= FX(232)) return;
    u16 q = a << 8, step = da ? da << 8 : 65536UL / n; if (da) q -= ((n - 1) * step) >> 1;
    u8 cl = mode & (CLF | CLB); if (cl) fogOpen(bx, by, cl == CLF ? 2 : 3, kind); mode &= ~(CLF | CLB);
    for (; n--; q += step) addTurnK(bx, by, q >> 8, v, turn, kind, mode);
    fogClose();
}
// ------------------------------------------------------------------ mini-boss : elan, freinage, tir ; huit deplacements en boucle
static void mid6Start(void) { memset(&bo, 0, sizeof bo); bo.kind = B_MID6; bo.x = SP(192); bo.y = SP(-16); bo.hp = bo.hpMax = 3000; bo.angle = 0x40; bossPhase = 0; }
static bool m6Fire(u16 f) {
    static u8 a; static s8 d; s16 x = bo.x, y = bo.y;
    switch (bo.mode) {
    case 0: return f >= 112;
    case 1:                                         // anneaux qui accelerent (la moitie des 18 boulettes a chaque image, en quinconce)
        if (f == 94) d = random() & 1 ? 1 : -1;
        if (f <= 114) { ringK(x, y, f & 1 ? a + 7 : a, 9, 0, 8, 0, DIRK(CROSS), 13); a += d; }
        break;
    case 2: if (stageT & 1) fireT(x, y, 0x12, BG_RANDOM_SPEED, 0, 16, 0, 9, 0, 0, 0); break;      // 9 au lieu de 12
    default: if (!(f & 15)) { for (u16 i = 0, v = tune(24); i < 4; i++, v += 16) { ringK(x, y, 0x80, 5, 8, v, -0x38, DIRK(CROSS), 1 | FIXV | CLB); ringK(x, y, 0, 5, 8, v, 0x38, DIRK(CROSS), 1 | FIXV | CLB); } se(SE_KILL); }
    }
    return f >= 128;
}
static bool m6Step(s16 a, u16 f) {                  // vrai quand le tir est fini
    if (a < -8) return FALSE;
    if (a < 0) { bo.pat = 1; return FALSE; }
    if (a < 30) { s16 vx, vy, k = a * 2; if (!a) se(SE_CHARGE); vel(&vx, &vy, bo.angle, 64 - k); bo.x += vx; bo.y += vy; bo.pat = k < 16 || k > 48 ? 2 : 3; return FALSE; }
    if (a < 40) { if (a == 30) se(SE_BLAST); bo.pat = 1; m6Fire(f); return FALSE; }
    bo.pat = 0; return m6Fire(f);
}
static void mid6Update(void) {
    static const u8 A[8] = {0x10, 0x70, 0x80, 0x80, 0x90, 0xF0, 0, 0}; u16 f = ++bo.f;
    if (!bossPhase) { bossDamage(FALSE); if (m6Step(f, f)) { bossPhase = 1; bo.f = 0; bo.angle = 0; bo.mode = 1; } return; }
    if (m6Step((s16)f - 64, f)) {
        if (!bo.side && bo.hp < 1000) { bo.side = 1; bonusUnits(10, 1280, bo.x, bo.y); clearBullets(); se(SE_BLAST); }
        bo.f = 0; bo.angle = A[bo.seen & 7]; bo.seen++; bo.mode = bo.side ? 3 : bo.seen & 1 ? 2 : 1;
    }
    bossDamage(TRUE); if (bo.hp <= 0 || bo.seen >= 20) midEnd(I_1UP);
}
// ------------------------------------------------------------------ fond d'Alice : hexagrammes animes par la palette, flammes laterales dans le meme plan
static u16 hexBuf[28 * 32]; static u8 hexOn, hexT, hexMir, cR, cG, cB, cSt; static u16 curAura;
typedef struct { s16 b; u8 on; } Flame; static Flame fw[2]; static u8 fwN[2][28];      // 0 = gauche, 1 = droite ; b : pointe basse, pixels PC-98 ; fwN : cases couvertes par rangee
#define FLAME_W(d) ((u16)(d) < 256 ? mul16(sin_tab[(d) >> 1], 75) >> 8 : 0)
#define T_FTIP (T_ENEMY + 81 + 36)
static void hexRow(u16 r) {                         // une rangee : fond (carte normale ou en miroir) et flammes par-dessus
    u16* d = hexBuf + r * 32; memcpy(d, st0->bossMap + (hexMir ? 1024 : 0) + r * 32, 56);
    for (u16 c = 0; c < fwN[0][r]; c++) d[c] = TA(3, T_FTIP + 4); for (u16 c = 0; c < fwN[1][r]; c++) d[27 - c] = TA(3, 0x800 | (T_FTIP + 4));
}
static void hexFill(void) { for (u16 r = 0; r < 28; r++) hexRow(r); DMA_queueDma(DMA_VRAM, hexBuf, VR_B, 28 * 32, 2); }
static void hexStart(void) {
    picOff(); hard(); bbT = st0->bossBg; bbN = st0->nBossBg; VDP_loadTileData(st0->bossBg, T_BOSSBG, st0->nBossBg, DMA); VDP_fillTileMapRect(BG_B, 0, 0, 0, 32, 32);
    memset(hexBuf, 0, sizeof hexBuf); memset(fwN, 0, sizeof fwN); scPix = 0; hexOn = 1; hexT = hexMir = 0; cR = cG = cB = cSt = 0; pal0 = 0; hexFill();
}
static void hexPal(void) {                          // meneur blanc, puis bleu clair et bleu : 9 et 18 images de retard, comme l'original
    if (pic && pic < P_END) return;                 // l'illustration de bombe garde ses couleurs
    static u16 c[11]; u16 k = hexT / 3 % 11, o = pal0; for (u16 i = 0; i < 11; i++) c[i] = o;
    c[k] = bossPhase >= 9 && bossPhase <= 12 ? 0x0EAA : 0x0EEE; if (hexT >= 9 || hexOn > 1) c[(k + 8) % 11] = 0x0EAA; if (hexT >= 18 || hexOn > 1) c[(k + 5) % 11] = 0x0E00;
    DMA_queueDma(DMA_CRAM, c, 4, 11, 2);
}
static void hexUpdate(void) {
    u16 p = bossPhase; if (!hexOn) return;
    if (p == 3 || p == 4) { if (cR < 96) cR += 2; }
    else if (p == 5 || p == 6) { if (cB < 96) { cB += 2; cR = cR > 2 ? cR - 2 : 0; } }
    else if (p == 9 || p == 10) { if (cR < 48) { cR++; if (cB) cB--; } }
    else if (p == 13 || p == 14) { if (cG < 64) { cG++; if (cR) cR--; if (cB) cB--; } }
    else if (p == 17) {
        if (!cSt) { if (cG) cG--; else cSt = 1; if (cR) cR--; if (cB) cB--; }
        else if (cSt == 1) { cR += 2; cG++; cB += 2; if (cR >= 128) cSt = 2; } else { cR = cR > 2 ? cR - 2 : 0; if (cG) cG--; cB = cB > 2 ? cB - 2 : 0; if (!cR) cSt = 1; }
    }
    u16 o = pal0; pal0 = (((cB * 7 + 127) / 255) << 9) | (((cG * 7 + 127) / 255) << 5) | (((cR * 7 + 127) / 255) << 1);
    if (++hexT >= 66) { hexT = 0; hexMir ^= 1; hexOn = 2; hexFill(); }        // au bout du cycle, la spirale tourne dans l'autre sens
    if (hexT % 3 == 0 || o != pal0) hexPal();
}
static void flameAdd(u8 right) { if (!fw[right].on) { fw[right].on = 1; fw[right].b = 0; } }
static void flames(void) {
    s16 qx = mul16(px, 7022) >> 12, qy = mul16(py, 7022) >> 12;               // joueur en pixels PC-98
    u16 lo = 28, hi = 0;
    for (u16 s = 0; s < 2; s++) {
        Flame* w = &fw[s]; if (!w->on) continue;
        w->b += 4; if (w->b >= 592) w->on = 0;
        s16 d = w->b - 7;
        for (u16 r = 0; r < 28; r++, d -= 14) {                               // 8 pixels MD = 13,7 pixels PC-98
            s16 e = d + ((r * 9) >> 5); if (e < 0 && !fwN[s][r]) break; u8 n = w->on && e >= 0 ? FLAME_W(e) >> 3 : 0;
            if (n != fwN[s][r]) { fwN[s][r] = n; if (r < lo) lo = r; if (r >= hi) hi = r + 1; hexRow(r); }
        }
        s16 B = w->b + 16, t = (B & ~15) + 15 - qy;                            // TH05 compare la hauteur du joueur (repere du terrain) a celle de la flamme a l'ecran : contact 16 pixels plus bas que le dessin
        if (t >= 0) { s16 k = t >> 4, a = ((B & 15) >> 1) + 8 * k, y = (B & ~15) - 16 * k; if (a < 128 && y >= 16 && y < 384) { s16 l = (sin_tab[a] >> 1) - 16; if (s ? qx > 384 - l : qx < l) touch = TRUE; } }
    }
    if (hi > lo) DMA_queueDma(DMA_VRAM, hexBuf + lo * 32, VR_B + lo * 64, (hi - lo) * 32, 2);
}
static void drawFlames(void) {                      // pointes : sprites, au pixel pres
    for (u16 s = 0; s < 2; s++) if (fw[s].on) {
        s16 y = mul16(fw[s].b, 149) >> 8;
        for (s16 d = 14; d < 256; d += 27, y -= 16) { s16 l = FLAME_W(d); spr(s ? PF - l - 6 : l - 10, y - 16, SZ(2, 2), TA(3, (s ? 0x800 : 0) | T_FTIP)); }
    }
}
// ------------------------------------------------------------------ lasers fixes : 48 images de visee, puis pleins
typedef struct { u8 on, a, age; s16 x, y; } Ray; static Ray ray[16]; static u8 rayI;
static void rayAdd(u8 a) { Ray* r = &ray[rayI]; rayI = (rayI + 1) & 15; r->on = 1; r->a = a; r->age = 0; r->x = bo.x; r->y = bo.y; se(SE_LASER); }
static void rayUpdate(void) {
    for (u16 i = 0; i < 16; i++) { Ray* r = &ray[i]; if (!r->on) continue; if (++r->age <= 48) { if (bossPhase == 10) r->a += i & 1 ? 1 : -1; } else if (r->age == 49) se(SE_LASER_ON); else if (r->age >= 91) r->on = 0; }
}
static void drawRays(void) {
    for (u16 i = 0; i < 16; i++) {
        Ray* q = &ray[i]; if (!q->on) { if (i < NLZ) lzKey[i] = 0; continue; }
        bool full = q->age >= 58 && q->age <= 82; s16 bx = PX(q->x), by = PX(q->y), c = sin_tab[q->a + 64], s = sin_tab[q->a], dx = px - bx, dy = py - by;
        if (full && mul16(dx, c) + mul16(dy, s) > 0) { s32 k = mul16(dx, s) - mul16(dy, c); if (k < 4 * 256 && k > -4 * 256) touch = TRUE; }
        if (i >= NLZ || (!full && ((frame ^ (i >> 1)) & 1))) continue;         // traits de visee : un sur deux a chaque image
        beam(i, bx, by, q->a, q->age <= 48 ? 1 : q->age < 58 ? 1 + ((q->age - 48) >> 1) : q->age <= 82 ? 5 : (92 - q->age) >> 1, 3);
    }
}
// ------------------------------------------------------------------ Alice et son grimoire
enum { X_STAY = 0, X_CAST = 1, X_RIGHT = 4, X_LEFT = 6 };
static u8 exP, exK, exA, ghost, exBlue; static s16 exX, exRx, exRy;      // exP : motif, exK : serie, exA : angle qui se poursuit d'un motif a l'autre
static void exImages(void);
static void exaliceStart(void) { exImages();
    memset(&bo, 0, sizeof bo); bo.kind = B_EXALICE; bo.x = SP(192); bo.y = SP(64); bo.hp = bo.hpMax = 26500; bo.hpEnd = 23800; bossPhase = 0; las.on = 0; curAura = 0xFFFF;
    memset(rib, 0, sizeof rib); memset(ray, 0, sizeof ray); memset(fw, 0, sizeof fw); rayI = 0; exP = exK = exA = ghost = exBlue = hexOn = 0; exX = SP(192);
}
static bool exTo(void) { bool l = bo.x > SP(192), a = toward(&bo.x, SP(192), 4, 2), b = toward(&bo.y, SP(64), 4, 1); bo.pat = l ? X_LEFT : X_RIGHT; if (a && b) { bo.pat = X_STAY; return TRUE; } return FALSE; }
static void exHit(bool hittable) {                  // elle devient intouchable pendant les bombes et un peu apres
    if (hittable && bombT) ghost = 39;
    if (ghost) { ghost--; bo.hurt = 0; return; }
    bossDamage(hittable);
}
static bool exFire(u16 f) {                         // f >= 64 ; vrai = motif termine
    static u8 u, v, w; s16 x = bo.x, y = bo.y;
    switch (exP) {
    case 0:                                         // eventails lances autour du joueur
        fireT(x, y, 0x10, BG_SPREAD | BG_AIMED, (rnd() & 0x78) - 64, 40 + (rnd() & 31), 84, 5, 12, 0, 0);
        if (!(f & 3)) se(SE_KILL); return f >= 128;
    case 1:                                         // un anneau sur deux s'arrete puis vise le joueur
        if (f == 64) u ^= 1;
        if (!(f & 3)) { exA += u ? 2 : -2; if (!(f & 7)) fireT(x, y, 0x13, BG_RING, exA, 64, 48, 12, 0, 0, 0); else ringK(x, y, exA, 8, 0, 64, 0, DIRK(V_RED), 5 | CLB); se(SE_KILL); }
        flystep((s16)f - 100); return f >= 128;
    case 2:                                         // fontaine soumise a la pesanteur, files visees
        if (!(f & 1)) { ringK(x, y, 0x80 + (rnd() & 127), 3, 12, 12 + (rnd() & 31), 0, kindOf(46), 11);
            if (!(f & 3)) { fireT(x + random() % SP(96) - SP(48), y + random() % SP(64) - SP(32), 0x12 | RAW, BG_STACK | BG_AIMED, 0, 48, 0, 0, 0, 4, 6); se(SE_KILL); } }
        return f >= 128;
    case 3: if (f == 64) u ^= 1;
        if (!(f & 7)) { exA += u ? 3 : -3; fireT(x, y, 0x13, BG_RING, exA, 88, 52, 22, 0, 0, 0); se(SE_KILL); } return f >= 128;
    case 4:                                         // paires de lasers qui se referment sur le joueur, anneaux
        if (f < 144 && !(f & 7)) { if (!(f & 15)) { rayAdd(aim(T106(x), T106(y)) + 0x30); fireT(x, y, 0x10, BG_RING, rnd(), 64, 68, 32, 0, 0, 0); } else rayAdd(aim(T106(x), T106(y)) - 0x30); }
        if (f >= 208) { rayI = 0; return TRUE; } return FALSE;
    case 5:                                         // rideau qui accelere
        if (!(f & 1)) { s16 ox = x + random() % SP(48) - SP(24); ringK(ox, y, aim(T106(ox), T106(y)), 7, 9, 64, 0, DIRK(D_GREEN), 13 | CLF); se(SE_KILL); }
        flystep((s16)f - 100); return f >= 128;
    case 6:                                         // eventails et trainees a tete chercheuse
        if (!(f & 15)) { fireT(x, y, 0x12, BG_SPREAD | BG_AIMED, 0, 56, 47, 9, 15, 0, 0); if (!(f & 63)) { cheeto(aim(T106(x), T106(y)) + (f & 127 ? -0x20 : 0x20), 48); se(SE_BLAST); } }
        return f >= 256;
    case 7: if (!(f & 7)) { cheeto(aim(T106(x), T106(y)) + (f & 15 ? -0x40 : 0x40), 64); se(SE_BLAST); } flystep(f & 31); return f >= 128;
    case 8:                                         // tenaille de boulettes, colonnes rapides, flammes par les cotes
        if (f == 64) { u = 0x40; v = 0; }
        if (!(f & 1)) {
            if (!(f & 3)) {
                fireT(x, y, 0x10, BG_SPREAD | BG_AIMED, u, 80, 0, 5, 6, 0, 0); fireT(x, y, 0x10, BG_SPREAD | BG_AIMED, -u, 80, 0, 5, 6, 0, 0);
                if (!v) { u -= 3; if (u <= 0x14) v = 1; } else { u += 3; if (u >= 0x40) v = 0; }
                if (!(f & 15)) { exRx = x + random() % SP(96) - SP(48); exRy = y + random() % SP(64) - SP(32); w = aim(T106(exRx), T106(exRy)); }
            }
            fireT(exRx, exRy, 0x12, BG_SINGLE, w, 96, 84, 0, 0, 0, 0);
        }
        if (!(f & 127)) { flameAdd(!(f & 255)); se(SE_BOMB); }
        if (f >= 256) flystep((s16)(f & 127) - 96); return FALSE;
    case 9:                                         // anneaux de plus en plus denses, un rebond
        if (f == 64) u = 8;
        if (!(f & 15)) { if (!(f & 127) && u < 14) u++; exA += 2; ringK(x, y, exA, u, 0, 32, 0, DIRK(D_BLUE), 2 | CLB); se(SE_KILL); } return FALSE;
    case 10:                                        // lasers projetes en essuie-glace
        if (f == 64) { u = 0; v = 0; }
        if (!(f & 3)) {
            if (!v) { u += 8; if (u >= 0x80) v = 1; } else { u -= 8; if (!u) v = 0; }
            if (!clearT) dartAdd(x, y, u, tune(88), 30, 2);
            se(SE_LASER);
        }
        if (f >= 256) flystep((s16)(f & 63) - 32);
        if (f >= 512 && !(f & 15)) fireT(x, y, 0x10, BG_RING | BG_AIMED, 0, 64, 68, 32, 0, 0, 0); return FALSE;
    default: {                                      // deux gerbes croisees, tirees du milieu de l'ecran, qui tournent de plus en plus vite
        static u8 s, ds, dn; y += SP(104); x = exX;
        if (f == 64) { exA = 0x20; s = ds = dn = 0; se(SE_CHARGE); }
        if (f < 128 || (f & 1)) return FALSE;
        fireT(x, y, 0x12 | FIXV, BG_SPREAD, f & 2 ? 0x80 - exA : exA, 48, 47, 3, 8, 0, 0);      // une gerbe a la fois (les deux dans l'original)
        se(SE_KILL); exA -= s;
        if (!(f & 31)) { s += ds; if (!dn) { if (++ds >= 16) dn = 1; } else if (!--ds) { exX = mul16(px, 7022) >> 8; return TRUE; } }
        return FALSE; }
    }
}
static bool exCast(u16 f) {
    gatherR = f >= 48 && f < 80 ? (80 - f) * 2 : 0;
    if (f == 48) { bo.pat = X_CAST; se(SE_CHARGE); }
    if (f < 64 || !exFire(f)) return FALSE;
    bo.f = 0; bo.mode = 0; bo.pat = X_STAY; return TRUE;
}
static void exNext(bool to, s16 next, u8 pat) {
    phaseWon(to, 20);
    rayI = 0; nextPhase(next); exP = pat; bo.pat = X_STAY;      // les lasers deja poses finissent leur cycle
}
static void exFinal(u16 f) {                        // gerbes opposees de plus en plus rapides ; elle balance de plus en plus large
    static u8 s;
    gatherR = f >= 64 && f < 96 ? (96 - f) * 2 : 0;
    if (f == 64) { bo.pat = X_CAST; se(SE_CHARGE); exA = rnd(); s = 0; }
    if (f < 128) return;
    s16 k = 3400 - bo.hp; k = clamp(k, 0, 3400);
    if (!(f & 1)) { u8 v = 40 + (mul16(k, 77) >> 12); fireT(bo.x, bo.y, 0x12, BG_SPREAD, f & 2 ? exA + 0x80 : exA, v, 116, 5, 21, 0, 0);      /* une gerbe a la fois */ exA += 7; se(SE_PULSE); }
    bo.x = SP(192) + (mul16(mul16(k, 77) >> 8, sin_tab[s]) >> 8); s += 2;
}
static void exaliceUpdate(void) {
    u16 f = ++bo.f, p = bossPhase; bool to = FALSE;
    switch (p) {
    case 0: exHit(FALSE); if (f >= 192) { bossPhase = 1; bo.f = 0; se(SE_BOMB); flash = 4; hexStart(); } break;
    case 1: exHit(FALSE); if (f >= 64) { bossPhase = 2; bo.f = 0; bo.mode = 1; bo.seen = 0; } break;
    case 2: case 6: case 10: case 14:
        if (bo.mode) exCast(f); else if (flystep((s16)f - 32)) { bo.f = 0; bo.mode = 1; to = ++bo.seen >= 32; exP = exK * 2 + (bo.seen & 1); }
        exHit(TRUE); if (to || bo.hp <= bo.hpEnd) exNext(to, p == 2 ? 21000 : p == 6 ? 15100 : p == 10 ? 9600 : 3400, 8 + (p >> 2));
        break;
    case 4: case 8: case 12:
        exCast(f); exHit(TRUE); to = f >= 4000; if (to || bo.hp <= bo.hpEnd) { exBlue = 1; exK++; exNext(to, p == 4 ? 18100 : p == 8 ? 12600 : 6800, exK * 2); } break;
    case 16: if (exCast(f)) to = ++bo.seen > 8; exHit(TRUE); if (to || bo.hp <= bo.hpEnd) exNext(to, 0, 12); break;
    case 17: exFinal(f); exHit(TRUE); if (bo.hp <= 0 || f >= 5000) { fw[0].on = fw[1].on = 0; memset(fwN, 0, sizeof fwN); hexFill(); memset(rib, 0, sizeof rib); bossEnd(); } break;
    case 18: bossDying(X_STAY); break;
    default: exHit(TRUE); if (exTo()) { bossPhase++; bo.f = 0; bo.mode = 1; }
    }
    if (bossPhase < 18) { ribUpdate(); rayUpdate(); if (hexOn) flames(); } hexUpdate();
}
static void exWarn(void) {                          // gerbes croisees : anneaux qui se referment sur le point de tir ; un sur deux a chaque image
    u16 f = bo.f; if (bossPhase != 16 || f < 64) return;
    for (u16 j = frame & 1; j < 4; j += 2) for (u16 w = 0; w < 2; w++) {       // w = 0 : rayon 256 toutes les 8 images avant le tir ; 1 : rayon 128 toutes les 16 images pendant
        s16 s0 = w ? (s16)(f & ~15) - (s16)(j << 4) : (s16)(f & ~7) - (s16)(j << 3), g = f - s0; if (g >= 32 || (w ? s0 < 128 : s0 < 64 || s0 >= 128)) continue;
        s16 r = (w ? 128 - 4 * g : 256 - 8 * g) * 7 / 12, cx = PX(exX), cy = PX(bo.y + SP(104)); u8 a = (s0 >> (w ? 4 : 3)) & 1 ? -2 * g : 2 * g;
        for (u16 i = 0; i < 8; i++, a += 32) { s16 dx, dy; vel(&dx, &dy, a, r); dx += cx; dy += cy; if (dx > 0 && dx < PF && dy > 0 && dy < PF && spi < 80) spr(dx - 4, dy - 4, SZ(1, 1), TA(2, T_DOT)); }
    }
}
static void drawAlice(void) {                       // halo du grimoire, lasers, flammes
    if (bo.kind != B_EXALICE) return;
    if (bossPhase >= 2 && bossPhase < 18 && bo.pat <= X_CAST && !ghost) {
        u16 a = (exBlue ? 4 : 0) + ((stageT & 15) >> 2); if (a != curAura) { curAura = a; DMA_queueDma(DMA_VRAM, (void*)(aura_spr + a * 288), (T_ENEMY + 81) * 32, 576, 2); }
        s16 x = PX(bo.x), y = PX(bo.y) - 4; u16 t = TA(3, T_ENEMY + 81); spr(x - 24, y - 24, SZ(3, 3), t); spr(x, y - 24, SZ(3, 3), t + 9); spr(x - 24, y, SZ(3, 3), t + 18); spr(x, y, SZ(3, 3), t + 27);
    }
    drawFlames(); drawRays(); exWarn();
}
