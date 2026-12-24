// journal fichier.M sortie.bin secondes : releve des ecritures de registres du pilote PMD, tick par tick (paires de 16 bits ; FFFF n = debut de tick, n = boucles faites)
#include "pmdwin/pmdwin.h"
#include <stdio.h>
#include <stdlib.h>
extern "C" { extern unsigned short jl[]; extern int jnb; }
int main(int c,char**v){ static PMDWIN p; if(!p.init(_T(".\\"))) return 1; FILE*f=fopen(v[1],"rb"); static uint8_t d[65536]; int n=(int)fread(d,1,65536,f); fclose(f);
 int e=p.music_load2(d,n); if(e) printf("load %d\n",e); p.setpcmrate(8000); p.setrhythmwithssgeffect(true); p.music_start(); static int16_t b[1024]; long N=(long)(atof(v[3])*8000); int bo=0;
 for(long i=0;i<N&&bo<2;i+=512){ p.getpcmdata(b,512); bo=p.getloopcount(); if(bo<0) { static int fin=0; if(++fin>40) break; bo=0; } }
 f=fopen(v[2],"wb"); fwrite(jl,2,jnb,f); fclose(f); printf("%d boucles %d\n",jnb/2,p.getloopcount()); return 0; }
