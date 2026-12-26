// Salle de musique, comme celle de TH05 (th02/op/m_music.cpp et th05/op/piano) : liste, commentaires de ZUN, claviers des notes jouees, et quatorze polygones
// qui tournent en tombant et laissent voir un ciel etoile cache dans l'image. Donnees : gen/salle.py. Inclus par main.c, apres title.h.
// Echelle 1/2 du PC-98 (640x400 -> 320x200, centre) ; plan A : textes et image, grille decalee de 4 lignes ; plan B : le ciel.
#include "salle_data.h"
#define SM_FAST __attribute__((optimize("O3"), noinline))
#define N_EDGE  280                             // cases traversees par un bord : 256 au plus en pratique ; deux jeux
enum { T_SKY = T_PIC, T_SIM = T_SKY + N_SMSKY, T_LST = T_SIM + N_SMPIC, T_COM = T_LST + 12 * 20, T_MIS = T_COM + 11 * 20, T_KEY = T_MIS + 96, T_EDG = T_KEY + 19, T_SMEND = T_EDG + 2 * N_EDGE };
_Static_assert(T_SMEND <= VR_A / 32, "memoire video de la salle de musique");
// ------------------------------------------------------------------ tampons du jeu, libres ici ; remis a zero en partant
#define smExp   ((u32*)slotMap)                 // 256 mots longs : un octet -> huit pixels
#define smRingF ((u8*)slotMap + 1024)
#define smRingP ((u8*)slotMap + 1280)
#define smCom   ((u16*)slotMap + 768)           // commentaire decompresse
#define smBit   ((u8*)fog)                      // un bit par pixel, une ligne sur deux : 28 rangees de 4 lignes de 40 octets
#define smSpan  ((s16*)young)                   // bords gauche et droit de chaque ligne
#define smLm    ((u16*)young + 224)             // carte des douze lignes de la liste
#define smMap   ((u16*)yg)
#define smFl    ((u8*)en)                       // etat des cases : 1 = touchee, 0x80 = pleine
_Static_assert(sizeof fog >= 28 * 160 && sizeof bullets >= 120 * 32 && sizeof young >= 448 + 480 && sizeof yg >= 2240 && sizeof en >= 1120 && sizeof slotMap >= 1536 + 640, "tampons de la salle de musique");
// ------------------------------------------------------------------ polygones : tache de fond, preemptee a chaque balayage
typedef struct { s16 x, y; s8 vx, vy, va; u8 a; } SmPoly;
static SmPoly smP[14]; static u16 smSeed, smAcc; static u32 smLast;
static volatile u16 smUpN[3], smUpT[3]; static volatile u8 smFlip; static u16 smFlips;
static u16 smRnd(void) { smSeed = smSeed & 1 ? (smSeed >> 1) ^ 0xB400 : smSeed >> 1; return smSeed; }
static void smInit(SmPoly* p, s16 y, s16 vx) { u16 r = smRnd() & 0x3FF; if (r >= 640) r -= 512; p->x = r; p->y = y; p->vx = vx ? vx : 1; smRnd(); p->vy = 2 + (smRnd() & 3); p->a = smRnd(); smRnd(); p->va = 4 - (smRnd() & 7); if (!p->va) p->va = 4; }
static void smMove(void) {                      // 56,42 pas par seconde, quel que soit le temps de calcul
    u32 t = vtimer; u16 d = t - smLast; smLast = t; if (d > 8) d = 8; smAcc += d * (IS_PAL_SYSTEM ? 289 : 241);
    for (; smAcc >= 256; smAcc -= 256) for (u16 i = 0; i < 14; i++) {
        SmPoly* p = &smP[i]; p->x += p->vx; p->y += p->vy; p->a += p->va; if (p->x <= 0 || p->x >= 639) p->vx = -p->vx;
        if (p->y >= 500) smInit(p, -100, 8 - (s16)(smRnd() & 15));
    }
}
extern void smEdges(const s16* v, u16 n, s16* span); extern void smBands(const s16* span, u8* flags, u8* bits, s16 y0, s16 y1, const s16* ext);
typedef struct { const u8* f; u16* m; const u16* sk; const u8* b; u32* out; const u32 *exp, *sky; u16 at, room, tile, col; } SmCut; extern u16 smCut(SmCut* c); extern const u8* smFlg;
_Static_assert(T_SKY == 16, "SM_TSKY dans salle.s"); extern void smClear(void* p, u16 n);      // salle.s
static SM_FAST void smDraw(u16 i) {
    static const u8 A[4][6] = {{0, 85, 170}, {0, 64, 128, 192}, {0, 51, 102, 153, 204}, {0, 42, 85, 128, 170, 213}};
    const SmPoly* p = &smP[i]; u16 n = (i >> 2) + 3; const u8* ang = A[n - 3]; s16 r = ((i & 3) << 4) + 64, v[14], *w = v, ext[4] = {999, 0, -999, 0}, cx = p->x >> 1, cy = (p->y >> 2) + 6, y0 = 999, y1 = -999;
    if (cy - 28 >= 112 || cy + 28 < 0) return;
    for (u16 k = n; k; k--) {
        const s16* t = sin_tab + (u8)(*ang++ + p->a); s16 x = cx + (s16)(mul16(t[64], r) >> 9), y = cy + (s16)(mul16(t[0], r) >> 10); *w++ = x; *w++ = y;
        if (y < y0) y0 = y; if (y > y1) y1 = y; if (x < ext[0]) { ext[0] = x; ext[1] = y; } if (x > ext[2]) { ext[2] = x; ext[3] = y; }
    }
    w[0] = v[0]; w[1] = v[1]; if (y0 < 0) y0 = 0; if (y1 > 112) y1 = 112; if (y0 >= y1 || ext[0] > 319 || ext[2] < 0) return;
    smEdges(v, n, smSpan); s16* s = smSpan + (y0 << 1); u16 h = y1 - y0;
    if (ext[0] < 0) { s16* q = s; for (u16 c = h; c; c--, q += 2) if (*q < 0) *q = 0; ext[0] = 0; } if (ext[2] > 319) { s16* q = s + 1; for (u16 c = h; c; c--, q += 2) if (*q > 319) *q = 319; ext[2] = 319; }
    smBands(smSpan, smFl + mulu(y0 >> 2, 40), smBit + mulu(y0, 40), y0, y1, ext);
}
static u16 smHalf, smFill, smEdgeN, smSet;
static const u8 smCap[3] = {80, 80, 120}; static u32* smBuf(u16 k) { return k == 2 ? (u32*)bullets : ePix + (k ? 640 : 0); }      // trois tampons : l'envoi se fait pendant le calcul suivant
static void smPush(void) { if (!smFill) return; smUpT[smHalf] = T_EDG + (smSet ? N_EDGE : 0) + smEdgeN - smFill; smUpN[smHalf] = smFill; smHalf = smHalf == 2 ? 0 : smHalf + 1; smFill = 0; }
static void smCells(void) {                     // cases vides, pleines (tuile du ciel) ou de bord (tuile du ciel decoupee)
    SmCut c = {smFl, smMap, sm_skymap, smBit, NULL, smExp, sm_sky, 0, 0, T_EDG + (smSet ? N_EDGE : 0), 40}; u16 more; smFlg = smFl; smEdgeN = 0;
    do {
        u16 cap = smCap[smHalf]; if (cap > N_EDGE - smEdgeN) cap = N_EDGE - smEdgeN; if (!cap) break; while (smUpN[smHalf]); c.out = smBuf(smHalf); c.room = cap; more = smCut(&c); smFill = cap - c.room; smEdgeN += smFill; smPush();
    } while (more);
    smSet ^= 1;
}
static void smTask(void) {
    while (TRUE) { smClear(smBit, 112); smClear(smFl, 28); smMove(); for (u16 i = 0; i < 14; i++) smDraw(i); while (smFlip); smCells(); smFlip = 1; }
}
// ------------------------------------------------------------------ notes jouees : le 68000 relit la partition compressee au rythme du pilote sonore
typedef struct { const u8 *s, *deb; u8* ring; u16 w; u8 pos, src, lit, len, off; } SmFlux;
static SmFlux smF, smQ; static u32 smTick; static u16 smWait; static u8 smNote[10], smOn[10], smHide[10], smVol[3]; static u16 smPer[3]; static const u8 *smVo, *smHa;
static SM_FAST u8 smByte(SmFlux* f) {                   // voir lz() dans gen/xgm2.py
    while (TRUE) {
        if (f->lit) { f->lit--; u8 c = *f->s++; f->ring[f->pos++] = c; return c; }
        if (f->off) { f->src = f->pos + *f->s++; f->off = 0; }
        if (f->len) { f->len--; u8 c = f->ring[f->src++]; f->ring[f->pos++] = c; return c; }
        u8 c = *f->s++; f->lit = c >> 5; f->len = c & 31; if (f->len == 1) f->len = 0; else if (f->len) f->off = 1;
    }
}
static void smSeek(SmFlux* f, u32 p) { f->s = f->deb + p; f->lit = f->len = f->off = 0; f->w = 0; }
static void smLoop(SmFlux* f) { u32 a = smByte(f), b = smByte(f), c = smByte(f); smSeek(f, a | b << 8 | c << 16); }
static u8 smPitch(u16 v) {                      // bloc et frequence du YM2612 -> demi-ton, 0 = do le plus grave du clavier
    static const u16 T[12] = {0, 663, 702, 744, 788, 835, 885, 937, 993, 1052, 1114, 1181}; s16 o = v >> 11; u16 f = v & 2047; if (!f) return 0xFF;
    while (f < 626) { f <<= 1; o--; } while (f >= 1251) { f >>= 1; o++; } u16 k = 11; while (f < T[k]) k--; o = (o - 1) * 12 + k; return o < 0 || o > 83 ? 0xFF : o;
}
static u8 smTone(u16 d) {                       // periode du PSG
    static const u16 T[12] = {0xFFFF, 3323, 3137, 2961, 2794, 2638, 2490, 2350, 2218, 2093, 1976, 1865}; s16 o = 0; if (!d) return 0xFF;
    while (d <= 1760) { d <<= 1; o += 12; } u16 k = 0; while (k < 11 && d < T[k + 1]) k++; o += k; return o > 83 ? 0xFF : o;
}
static void smKey(u16 c, bool on) { if (on && smOn[c]) smHide[c] = 2; smOn[c] = on; }      // une note rejouee : la touche se releve un instant
static SM_FAST void smFmTick(void) {
    SmFlux* f = &smF; if (f->w) { f->w--; return; }
    while (TRUE) {
        u8 c = smByte(f), k = c & 7;
        switch (c >> 4) {
        case 0: f->w = c == 15 ? 15 + smByte(f) : c; return;
        case 1: { u8 i = smByte(f); if ((c & 3) == 2) { if (!i) smOn[7] = 0; else if (i >= PCM_NOTE) { smKey(7, TRUE); smNote[7] = smHa[i - PCM_NOTE]; } } break; }
        case 2: for (u16 i = 0; i < 30; i++) smByte(f); break;
        case 3: { u16 h = smByte(f); h = h << 8 | smByte(f); smNote[k] = smPitch(h & 0x7FFF); if (h & 0x8000) smKey(k, TRUE); break; }
        case 4: smOn[k] = 0; break;
        case 9: smByte(f); break;
        case 14: { u8 r = smByte(f), h = smByte(f); smByte(f); u8 l = smByte(f); for (u16 i = 4; i < (u16)(k + 1) * 2; i++) smByte(f); smNote[r == 0xAD ? 8 : 9] = smPitch((h & 63) << 8 | l); break; }      // FM3 partagee en deux parties
        case 15:
            if (c == 0xFF) { smLoop(f); return; }
            if (c == 0xF8) { u8 v = smByte(f); if (v & 0x30) { if (!smOn[8]) smKey(8, TRUE); } else smOn[8] = 0; if (v & 0xC0) { if (!smOn[9]) smKey(9, TRUE); } else smOn[9] = 0; } else if (c == 0xF9) smByte(f);
        }
    }
}
static SM_FAST void smPsgTick(void) {
    SmFlux* f = &smQ; if (f->w) { f->w--; return; }
    while (TRUE) {
        u8 c = smByte(f); if (c < 14) { f->w = c; return; } if (c == 14) { f->w = 14 + smByte(f); return; } if (c == 15) { smLoop(f); return; }
        if (c & 0x80) { u8 k = (c >> 4) & 3; if (k < 3) smVol[k] = c & 15; } else { u8 k = (c >> 2) & 3, l = smByte(f); if (k < 3) smPer[k] = (c & 3) << 8 | l; }
    }
}
static void smPlay(const u8* m) {               // joue la case m de musTab, clavier synchronise
    mForce(m); const u8* p = musiques + musPack[m[0]]; const u8 *a = p + 0x200 + m[1] * 2, *b = a + 0x100; smVo = musVoies[(m - musTab[0]) >> 1]; smHa = musHaut[m[0]];
    smF.deb = p + 0x400 + ((u32)(a[0] | a[1] << 8) << 8); smQ.deb = p + 0x400 + ((u32)(p[4] | p[5] << 8) << 8) + ((u32)(b[0] | b[1] << 8) << 8);
    smF.ring = smRingF; smQ.ring = smRingP; smF.pos = smQ.pos = 0; smSeek(&smF, 0); smSeek(&smQ, 0); memset(smOn, 0, sizeof smOn); memset(smHide, 0, sizeof smHide); memset(smVol, 15, sizeof smVol); smTick = 0; smWait = 4;
}
static inline void smSpr(s16 x, s16 y, u16 size, u16 attr) { VDPSprite* q = sp++; q->y = y + 128; q->size = size; q->link = ++spi; q->attribut = attr; q->x = x + 128; }
static SM_FAST void smKeySpr(u16 line, u8 n) {
    static const u8 X[12] = {0, 2, 3, 5, 6, 9, 11, 12, 14, 15, 17, 18}, K[12] = {0, 2, 1, 2, 1, 0, 2, 1, 2, 1, 2, 1}; if (n > 83) return;
    u16 o = divu(n, 12), s = n - o * 12; smSpr(172 + mulu(o, 21) + X[s], 44 + (line << 3) + line, SZ(1, 1), 0x8000 | (T_KEY + 16 + K[s]));
}
static SM_FAST void smPiano(void) {
    if (smWait) { smWait--; return; }
    u32 e = XGM2_getElapsed(); for (u16 n = 0; smTick < e && n < 40; n++, smTick++) { smFmTick(); smPsgTick(); }
    dbg[0] = smTick; dbg[1] = e;
    for (u16 p = 0; p < 5; p++) { u8 v = (smVo[p >> 1] >> ((p & 1) << 2)) & 15; if (v < 10 && smOn[v]) { if (smHide[v]) smHide[v]--; else smKeySpr(p, smNote[v]); } }
    for (u16 p = 0; p < 2; p++) if (smVol[p] < 15) smKeySpr(5, smTone(smPer[p]));
}
// ------------------------------------------------------------------ textes : une ligne de 160 pixels, puis des tuiles posees sur l'image
static u8 smL[8][22];
static u16 smCh(u16 x, u16 c, bool put) {       // c : signe de sm_font, ou 0x8000 | signe de jp8 ; rend l'abscisse suivante
    const u8* q; u16 w; if (c & 0x8000) { q = jp8[c & 0x1FFF]; w = 8; if (!(*(u32*)q | *(u32*)(q + 4))) return x + 4; } else { if (!c) return x + 3; q = sm_font[c].b; w = sm_font[c].w + 1; }
    if (put && x < 160) for (u16 y = 0; y < 8; y++) { u16 v = (u16)(q[y] << 8) >> (x & 7); u8* d = &smL[y][x >> 3]; d[0] |= v >> 8; d[1] |= v; }
    return x + w;
}
static u16 smStr(u16 x, const char* s, bool put) { while (*s) { if (*(const u8*)s & 0x80) { x = smCh(x, 0x8000 | J_CODE(s), put); s += 2; } else x = smCh(x, *s++ - 32, put); } return x; }
static void smMid(const char* s, u16 a, u16 b) { u16 w = smStr(0, s, FALSE), l = b - a; smStr(w < l ? a + ((l - w) >> 1) : a, s, TRUE); }
static u16 smPicT(u16 x, u16 y) { u16 k = sm_picmap[y * 40 + x]; return k ? T_SIM + k : 0; }
static u32 smTiles(u16 t, u16 n, u16 x, u16 y) {       // y < 28 : melange avec l'image de fond ; rend les cases non vides
    u32 m = 0;
    for (u16 i = 0; i < n; i++, t++) {
        u32 d[8], v = 0; for (u16 k = 0; k < 8; k++) v |= d[k] = jBits(smL[k][i]); if (!v) continue; m |= 1UL << i; u16 b = y < 28 ? smPicT(x + i, y) : 0;
        if (b) { *(vu32*)VDP_CTRL_PORT = VDP_READ_VRAM_ADDR((u32)b << 5); for (u16 k = 0; k < 8; k++) d[k] |= *(vu32*)VDP_DATA_PORT & ~d[k]; }
        VDP_loadTileData(d, t, 1, CPU);
    }
    memset(smL, 0, sizeof smL); return m;
}
static void smCase(u16 y, u16 x, u16 n, u16 t, u32 m, u16 pal) { for (u16 i = 0; i < n; i++, m >>= 1) VDP_setTileMapXY(BG_A, m & 1 ? TA(pal, t + i) : smPicT(x + i, y), x + i, y); }
static u16 smLd; static void smLi(u16 r, u16 t, u32 m, u16 pal) { u16* d = smLm + r * 20; for (u16 i = 0; i < 20; i++, m >>= 1) d[i] = m & 1 ? TA(pal, t + i) : smPicT(i, 7 + r); smLd |= 1 << r; }      // ligne de la liste, affichee au balayage suivant
static u16 smMis; static void smFix(u16 y, u16 x, u16 n, u16 pal) { smCase(y, x, n, smMis, smTiles(smMis, n, x, y), pal); smMis += n; }
static void smUnpack(u16 id) {                  // commentaire id -> smCom, fini par 0xFFFF
    static const struct { const u16* sym; const void* pair; const u8 *len, *txt; u16 n; } T[5] = {{sc_sym0, sc_pair0, sc_len0, sc_txt0, SC_NSYM0}, {sc_sym1, sc_pair1, sc_len1, sc_txt1, SC_NSYM1}, {sc_sym2, sc_pair2, sc_len2, sc_txt2, SC_NSYM2}, {sc_sym3, sc_pair3, sc_len3, sc_txt3, SC_NSYM3}, {sc_sym4, sc_pair4, sc_len4, sc_txt4, SC_NSYM4}};
    u16 bits = lang == JP ? 9 : 8, n = T[lang].len[id], st[40], sp_ = 0; u16* o = smCom; u32 pos = 0; for (u16 i = 0; i < id; i++) pos += T[lang].len[i]; pos *= bits;
    while (n--) {
        const u8* p = T[lang].txt + (pos >> 3); u32 v = (u32)p[0] << 16 | p[1] << 8 | p[2]; st[sp_++] = (v >> (24 - bits - (pos & 7))) & ((1 << bits) - 1); pos += bits;
        while (sp_) {
            u16 k = st[--sp_]; if (k < T[lang].n) { *o++ = T[lang].sym[k]; continue; } k = (k - T[lang].n) << 1;
            if (bits == 9) { const u16* q = (const u16*)T[lang].pair + k; st[sp_++] = q[1]; st[sp_++] = q[0]; } else { const u8* q = (const u8*)T[lang].pair + k; st[sp_++] = q[1]; st[sp_++] = q[0]; }
        }
    }
}
// ------------------------------------------------------------------ image : la tache de fond occupe tout le temps libre, le reste suit le balayage
static s16 smCy; static u16 smNext, smTime, smRep;
static void smFrame(void) {
    sp = vdpSpriteCache; spi = 0; if (smCy) { smSpr(0, smCy, SZ(2, 2), 0x8000 | T_KEY); for (u16 x = 16; x < 144; x += 32) smSpr(x, smCy, SZ(4, 2), 0x8000 | (T_KEY + 4)); smSpr(140, smCy, SZ(2, 2), 0x8000 | (T_KEY + 12)); } smPiano(); tSprites();
    u16 n = 0, z[3], nz = 0, next = smNext;
    while (smUpN[next] && n + smUpN[next] <= 160) { u16 k = next; DMA_queueDma(DMA_VRAM, smBuf(k), smUpT[k] * 32, smUpN[k] * 16, 2); n += smUpN[k]; z[nz++] = k; next = k == 2 ? 0 : k + 1; if (nz == 3) break; }
    smNext = next; bool flip = smFlip && n <= 60 && !(smUpN[next] && nz < 3); if (flip) for (u16 r = 0; r < 28; r++) DMA_queueDma(DMA_VRAM, smMap + r * 40, VR_B + r * 128, 40, 2);
    if (smLd) { for (u16 r = 0; r < 12; r++) if (smLd >> r & 1) DMA_queueDma(DMA_VRAM, smLm + r * 20, VR_A + (7 + r) * 128, 20, 2); smLd = 0; }
    TSK_userYield();                            // rend la main au debut du balayage suivant ; tout est deja en file, l'envoi tient dans le balayage
    Z80_enableBusProtection(); waitSubTick(10); u16 q = DMA_getQueueSize(); if (q) { u8 inc = VDP_getAutoInc(); flushQueue(q); DMA_clearQueue(); VDP_setAutoInc(inc); } Z80_disableBusProtection();
    SYS_doVBlankProcessEx(IMMEDIATELY); while (nz) smUpN[z[--nz]] = 0; if (flip) { smFlip = 0; dbg[3] = ++smFlips; } lastV = vtimer; frame++; t0 = now(); joyOld = joy; joy = JOY_readJoypad(JOY_1);
}
static void smFade(bool out) { for (u16 k = 0; k <= 8; k++) { eTone(out ? k : 8 - k, E_BLACK); smFrame(); smFrame(); } }
static const char* smTitle(u16 g, u16 i, bool jp) { const char* s = g < 4 ? mus_old[jp][musOld[g] - musOld[0] + i] : jp ? mus_jp[i] : mus_title_name[i]; return s; }
static void musicRoom(void) {
    static const u8* const M[23] = {mus_title, mus_stage, mus_sara, mus_stage2, mus_louise, mus_stage3, mus_alice, mus_stage4, mus_duo, mus_yuki, mus_mai, mus_stage5, mus_yumeko, mus_stage6, mus_shinki, mus_stage7, mus_exalice, mus_ed00, mus_ed01, mus_ed02, mus_cast, mus_staff, mus_name};
    static const char* const G[5] = {"1  Highly Responsive to Prayers", "2  Story of Eastern Wonderland", "3  Phantasmagoria of Dim.Dream", "4  Lotus Land Story", "5  Mystic Square"}; static const u8 nb[5] = {14, 18, 24, 28, 23}, NB0[5] = {0, 14, 32, 56, 84};
    static const u16 PAL[16] = {0x0602, 0x0000, 0x0804, 0x0E68, 0x0EAC, 0x0800, 0x0EAE, 0x0A48, 0x0EEE, 0x0EAA, 0x0E88, 0, 0, 0, 0, 0x0EAA};
    static u16 g = 4; u16 cur = 0, on = 0, top = 0, comK = 0, comN = 0, fade = 0; const u16* com = NULL; u8 has[12]; u32 mask[12], cm[11];
    eFade(TRUE, E_BLACK, 1); XGM2_stop(); endScreen(FALSE); dbg[7] = 0xA300; jOpaque = 0;
    for (u16 i = 0; i < 256; i++) smExp[i] = jBits(i);
    VDP_loadTileData(sm_sky, T_SKY, N_SMSKY, DMA); pkTiles(sm_pic, T_SIM, N_SMPIC); VDP_loadTileData(sm_spr, T_KEY, 19, DMA); VDP_setVerticalScroll(BG_A, -4);
    for (u16 y = 0; y < 28; y++) for (u16 x = 0; x < 40; x++) VDP_setTileMapXY(BG_A, smPicT(x, y), x, y);
    for (u16 i = 0; i < 64; i++) ePal[i] = PAL[i & 15]; ePal[16 + 15] = 0x0EEE; ePal[32 + 15] = 0x0EAE; memset(smL, 0, sizeof smL); smMis = T_MIS + 18;
    #define SM_A(k) (SM_ARROWS + (k))
    for (u16 k = 0; k < 2; k++) { u16 x = smStr(46, "------ ", TRUE); x = smCh(x, SM_A(4 + k), TRUE); smStr(x, " ------", TRUE); smFix(k ? 19 : 6, 0, 16, 0); }
    smCh(smCh(3, SM_A(0), TRUE), SM_A(1), TRUE); smStr(18, "Game", TRUE); smFix(22, 0, 8, 1); smCh(smCh(3, SM_A(2), TRUE), SM_A(3), TRUE); smStr(18, "Music", TRUE); smFix(23, 0, 8, 1);
    smStr(6, "A", TRUE); smStr(18, "Quit", TRUE); smFix(24, 0, 7, 1); smStr(6, "B", TRUE); smStr(18, "Play", TRUE); smFix(25, 0, 7, 1);
    { const char* c = "(C)1996,1997,1998 ZUN"; u16 w = smStr(0, c, FALSE); smStr(102 - w, c, TRUE); smFix(25, 27, 13, 1); }
    smSeed = random() | 1; for (u16 i = 0; i < 14; i++) smInit(&smP[i], (smRnd() & 255) + (smRnd() & 127), 4 - (s16)(smRnd() & 7)); smNext = smAcc = smHalf = smFill = smSet = smFlips = 0; smUpN[0] = smUpN[1] = smUpN[2] = smFlip = 0; smLast = vtimer;
    TSK_userSet(smTask); bool page = TRUE, noir = TRUE, wait = FALSE; smCy = 0; smLd = 0; smRep = 0; smTime = 0; joyOld = joy = 0xFFFF;
    while (TRUE) {
        u16 n = nb[g];                          // la ligne n : retour au titre
        if (page) {                             // jeu choisi : son premier morceau part aussitot, comme l'original
            page = FALSE; cur = on = top = 0; memset(has, 0xFF, sizeof has); smMid(lang == JP ? mus_game_jp[g] : G[g], 12, 146); smCase(3, 1, 17, T_MIS + 1, smTiles(T_MIS, 18, 0, 0xFF) >> 1, 1);
            for (u16 r = 0; r < 12; r++) smLi(r, 0, 0, 0); wait = TRUE; smPlay(g < 4 ? musTab[musOld[g]] : M[0]); com = NULL; comK = 1;
        }
        if (comK == 1) { for (u16 r = 0; r < 11; r++) smCase(r ? 11 + r : 3, 20, 20, 0, 0, 0); comK = 2; dbg[6] = g << 8 | on; }
        else if (comK == 2) {                   // titre du commentaire : toujours le titre d'origine
            smUnpack(NB0[g] + on); com = smCom; comN = 1; const char* t = smTitle(g, on, TRUE); char b[48]; u16 k = 0; for (const char* s = "<< "; *s;) b[k++] = *s++; for (const char* s = t + 4; *s && k < 44;) b[k++] = *s++; for (const char* s = " >>"; *s;) b[k++] = *s++; b[k] = 0;
            u16 x = smStr(0, "No.", TRUE); if (*t != ' ') x = smCh(x, *t - 32, TRUE); x = smCh(x, t[1] - 32, TRUE); smMid(b, x + 3, 160); cm[0] = smTiles(T_COM, 20, 20, 3); comK = 3;
        } else if (comK == 3) {                 // une ligne par image, puis tout apparait
            u16 x = 0; if (comN == 1 && g < 4) x = smStr(0, mus_game_jp[g] + 8, TRUE) + 4;
            while (*com < 0xFFFE) x = smCh(x, *com++, TRUE); cm[comN] = smTiles(T_COM + comN * 20, 20, 20, 11 + comN); comN++;
            if (*com++ == 0xFFFF || comN == 11) { comK = 4; fade = 0; }
        } else if (comK == 4) {
            static const u16 F[5] = {0x0624, 0x0846, 0x0A68, 0x0C8A, 0x0EAE}; if (!(fade & 1)) { ePal[32 + 15] = F[fade >> 1]; if (!noir) eTone(0, E_BLACK); }
            if (!fade) for (u16 r = 0; r < comN; r++) smCase(r ? 11 + r : 3, 20, 20, T_COM + r * 20, cm[r], 2); if (++fade > 8) comK = 0;
        }
        u16 k = 0; for (u16 r = 0, s = modu(top, 12); r < 12 && k < 3 && !wait; r++, s = s == 11 ? 0 : s + 1) {      // lignes de la liste pas encore dessinees
            u16 i = top + r; if (i > n || has[s] == i || (i == n && comK == 3)) continue; k++; has[s] = i;
            if (i == n) { smUnpack(107); u16 w = 0; for (const u16* q = smCom; *q < 0xFFFE;) w = smCh(w, *q++, FALSE); w = (158 - w) >> 1; for (const u16* q = smCom; *q < 0xFFFE;) w = smCh(w, *q++, TRUE); } else { const char* t = smTitle(g, i, lang == JP); if (*t != ' ') smCh(3, *t - 32, TRUE); smCh(8, t[1] - 32, TRUE); smMid(t + 4, 14, 156); }
            mask[s] = smTiles(T_LST + s * 20, 20, 0, 0xFF); smLi(r, T_LST + s * 20, mask[s], i == on);
        }
        wait = FALSE; smCy = 59 + ((cur - top) << 3);
        if (noir) { if (comK || smFlips < 2) { smFrame(); continue; } noir = FALSE; smFade(FALSE); joyOld = joy; }
        smFrame(); u16 pr = joy & ~joyOld; if (joy & BUTTON_DIR) smRep++; else smRep = 0; if (smRep >= 24) { smRep = 20; pr |= joy & (BUTTON_UP | BUTTON_DOWN); }
        u16 o = top; if (pr & BUTTON_UP) cur = cur ? cur - 1 : n; else if (pr & BUTTON_DOWN) cur = cur == n ? 0 : cur + 1;
        if (cur < top) top = cur; if (cur > top + 11) top = cur - 11;
        if (o != top) for (u16 r = 0; r < 12; r++) { u16 i = top + r, s = modu(i, 12); if (has[s] == i) smLi(r, T_LST + s * 20, mask[s], i == on); else { smLi(r, 0, 0, 0); wait = TRUE; } }
        if (pr & (BUTTON_LEFT | BUTTON_RIGHT)) { g = pr & BUTTON_LEFT ? (g ? g - 1 : 4) : g == 4 ? 0 : g + 1; page = TRUE; continue; }
        if (pr & BTN_OK) {
            if (cur == n) break;
            u16 p = on; on = cur; for (u16 r = 0; r < 12; r++) { u16 i = top + r, s = modu(i, 12); if ((i == p || i == on) && has[s] == i) smLi(r, T_LST + s * 20, mask[s], i == on); }
            smPlay(g < 4 ? musTab[musOld[g] + on] : M[on]); comK = 1;
        }
        if (pr & BTN_NO) break;
    }
    XGM2_stop(); smVol[0] = smVol[1] = 15; memset(smOn, 0, sizeof smOn); smFade(TRUE); eOff = TRUE; TSK_stop(); smUpN[0] = smUpN[1] = smUpN[2] = smFlip = 0;
    memset(fog, 0, sizeof fog); memset(bullets, 0, sizeof bullets); memset(young, 0, sizeof young); memset(yg, 0, sizeof yg); memset(en, 0, sizeof en); memset(slotMap, 0, sizeof slotMap); memset(ePix, 0, sizeof ePix);
}
