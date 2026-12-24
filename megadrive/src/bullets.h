#pragma once
#include <genesis.h>
#define MAX_BULLETS 400
#define FX(p) ((p) << 6)                 // 10.6
// x,y : coin haut-gauche de la boite 8x8 + 8 px (donc centre + 4 px). Zone vivante : 0..231 px
typedef struct { u16 x, y; s16 vx, vy; u16 tab; } Bullet;      // vx bit0 = deja frolee
typedef struct {
    Bullet* arr;      // 0
    u16 count;        // 4
    u16 px, py;       // 6, 8   joueur : centre + 4 px - 20 px (coin de la boite d'alerte)
    u16 hit, graze;   // 10, 12
    u16* map;         // 14     (map - 1 mot)
    VDPSprite* sat;   // 18     prochain sprite libre
    u16 satIndex;     // 22
    u16 satMax;       // 24
    u16 overwritten;  // 26     conflits non resolus (plus de sprite)
    Bullet* end;      // 28
    u16 near;         // 32     au moins une boulette a moins de 20 px
    u16 resDir;       // 34     sprites laisses aux lasers par les autres boulettes orientees
    u16 lasN;         // 36     troncons de laser dessines
    u16 dirLim;       // 38     indice de sprite a partir duquel les kunais passent dans le plan A (calcule par bullets_run)
    const u16* dtab[11];                     // 40 cases du plan A par famille (0 : pas chargee)
    struct { u16 on, last; } duse[11];       // 84 famille demandee dans cette image
} BulletCtx;
extern BulletCtx ctx;
void bullets_run(void);
void map_clear(u16* map30rows);
