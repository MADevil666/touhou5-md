// Langue des textes : anglais (police de base), francais, espagnol, portugais (lettres accentuees a la place de signes inutilises), japonais (glyphes 8x8 et 8x12 charges a la demande).
// Donnees : gen/lang.py. Inclus par main.c.
#include "lang_data.h"
static u8 lang; static bool fontPlain;          // fontPlain : police d'origine complete (records, salle de musique)
static u32 ePix[1280];                          // tampon de tuiles partage (fins, menus, dialogues)
static void pkTiles(const u16* p, u16 t, u16 n) {      // tuiles compressees (gen/pack.py), par blocs de 128
    while (n) { u16 k = n > 128 ? 128 : n; lz4w_unpack((const u8*)(p + 1), (u8*)ePix); VDP_loadTileData(ePix, t, k, DMA); p += 1 + (*p >> 1); t += k; n -= k; }
}
static const char* tx(u16 id) { return ui_text[lang][id]; }
static u16 tlen(const char* s) { u16 n = 0; while (*s) { if (*(const u8*)s & 0x80) s++; s++; n++; } return n; }      // largeur en cases
static TileSet* fontGet(void) {
    TileSet* ts = unpackTileSet(&font_default, NULL); const Accent* a = lang_acc[lang];
    static const u32 tilde[8] = {0, 0, 0x0FFF00FF, 0xFFFFFFFF, 0xFF00FFF0, 0, 0, 0}; memcpy((u32*)ts->tiles + 94 * 8, tilde, 32);      // la police de SGDK n'a qu'une fleche a cette place
    if (a && !fontPlain) for (; a->c; a++) memcpy((u32*)ts->tiles + a->c * 8, a->t, 32);
    return ts;
}
#define J_CODE(s) (((((const u8*)(s))[0] & 0x7F) << 6) | (((const u8*)(s))[1] & 0x3F))
static const u32 jNib[16] = {0, 0xF, 0xF0, 0xFF, 0xF00, 0xF0F, 0xFF0, 0xFFF, 0xF000, 0xF00F, 0xF0F0, 0xF0FF, 0xFF00, 0xFF0F, 0xFFF0, 0xFFFF};
static u32 jBits(u8 b) { return (jNib[b >> 4] << 16) | jNib[b & 15]; }
// ------------------------------------------------------------------ 8x8 : une tuile par signe different, chargee a sa premiere apparition
static u8 jMap[N_JP8]; static u16 jBase; static u8 jN, jOpaque; static u16 jSlot(u16 n);
static void jReset(u16 base, u8 opaque) { memset(jMap, 0, sizeof jMap); jBase = base; jN = 0; jOpaque = opaque; }      // opaque : fond couleur 1 (jeu) ; sinon ombre en couleur 1
static u16 jTile(const char* s) {               // acces direct au VDP : en jeu, precharger apres hard()
    u16 g = J_CODE(s);
    if (!jMap[g]) {
        u32 t[8]; const u8* q = jp8[g];
        for (u16 y = 0; y < 8; y++) { u8 b = q[y], u = y ? q[y - 1] : 0, sh = jOpaque == 1 ? 0xFF : (b >> 1) | u | (u >> 1); u32 m = jBits(b); t[y] = m | (jBits(sh) & ~m & 0x11111111); }
        VDP_loadTileData(t, jOpaque == 2 ? jSlot(jN) : jBase + jN, 1, CPU); jMap[g] = ++jN;
    }
    return jOpaque == 2 ? jSlot(jMap[g] - 1) : jBase + jMap[g] - 1;
}
static void jLoad(const char* s) { while (*s) { if (*(const u8*)s & 0x80) jTile(s++); s++; } }
// ------------------------------------------------------------------ 8x12 : quatre lignes dans six rangees ; deux lignes voisines partagent la rangee du milieu
static u16 jc[4][40]; static u8 jCol[4];        // codes (glyphe + 1) et couleurs des lignes
static u16 jSet(const char* s, u16 k, u16 x) { u16 n = 0; while (*s && x < 40) { jc[k][x++] = J_CODE(s) + 1; s += 2; n++; } return n; }
static void jDraw(u32* d, u16 pair, u16 x, u16 n, u32 bg) {      // n colonnes de 3 tuiles
    for (; n--; x++) for (u16 k = pair * 2; k < pair * 2 + 2; k++) {
        u16 g = jc[k][x]; if (g < 2) { for (u16 y = 0; y < 12; y++) *d++ = bg; continue; }
        const u8* q = jp12[g - 1]; u32 c = 0x11111111UL * jCol[k]; for (u16 y = 0; y < 12; y++) { u32 m = jBits(*q++); *d = (m & c) | (bg & ~m); d++; }
    }
}
