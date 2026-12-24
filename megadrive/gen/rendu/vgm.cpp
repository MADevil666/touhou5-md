// vgm fichier.vgm sortie.wav secondes masque [gainPSG] : bits 0-4 FM, 5 echantillons, 6-8 PSG, 9 bruit ; sortie stereo 44100
extern "C" {
#include "nuked/mamedefs.h"
#include "nuked/ym3438.h"
}
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
typedef unsigned char u8; typedef unsigned int u32;
#define STUBS cb.SetClock=(decltype(cb.SetClock))st0; cb.Write=(decltype(cb.Write))st1; cb.Read=(decltype(cb.Read))st2; cb.Reset=(decltype(cb.Reset))st3;
static void st0(void*,int){} static void st1(void*,int,int){} static int st2(void*){return 0;} static void st3(void*){}
int main(int c,char**v){
  FILE*f=fopen(v[1],"rb"); std::vector<u8> d(8<<20); d.resize(fread(&d[0],1,d.size(),f)); fclose(f);
  std::vector<int> dummy; double secs=atof(v[3]); int keep=strtol(v[4],0,0); double pg=c>5?atof(v[5]):1.0;
  static ym3438_t chip; OPN2_SetChipType(ym3438_mode_ym2612); static OPN2mod_psg_callbacks cb; memset(&cb,0,sizeof cb); STUBS
  OPN2_Reset(&chip,0,&cb,0,0);
  OPN2_WriteBuffered(&chip,0,0x29); OPN2_WriteBuffered(&chip,1,0x80);
  size_t p=0x34+*(u32*)&d[0x34]; size_t loop=0x1C+*(u32*)&d[0x1C];
  std::vector<std::vector<u8> > bank; int per[4]={1,1,1,0},vol[4]={15,15,15,15},lat=0; double cnt[4]={0},out[4]={1,1,1,1}; u32 lfsr=0x8000; int nout=0;
  int st=-1; double sp=0; double fsr=7670454/144.0; long N=(long)(secs*44100); std::vector<short> o(N*2); long n=0; double fmt=0; double L=0,R=0; int dac=128,dsent=-1;
  std::vector<std::pair<int,int> > q; size_t qi=0;
  while(n<N){
    // une image de commandes
    q.clear(); qi=0;
    for(;;){ u8 k=d[p];
      if(k==0x52||k==0x53){ int a=d[p+1],x=d[p+2]; int port=(k&1)*2;
        if(a==0x2B) x=0x80; int ok=1; if(a==0x28){int ch=x&3; if(x&4) ch+=3; int idx=ch; if(idx<5&&!(keep>>idx&1)) x&=7;} q.push_back(std::make_pair(port,a)); q.push_back(std::make_pair(port|1,x)); p+=3; }
      else if(k==0x50){ int x=d[p+1]; p+=2; if(x&0x80){ lat=x>>4&7; int ch=lat>>1; if(lat&1) vol[ch]=x&15; else if(ch<3) per[ch]=(per[ch]&0x3f0)|(x&15); else {per[3]=x&7; lfsr=0x8000;} } else { int ch=lat>>1; if(lat&1) vol[ch]=x&15; else if(ch<3) per[ch]=(per[ch]&15)|(x&63)<<4; } }
      else if(k==0x67){ u32 l=*(u32*)&d[p+3]; bank.push_back(std::vector<u8>(d.begin()+p+7,d.begin()+p+7+l)); p+=7+l; }
      else if(k==0x90||k==0x91||k==0x95) { if(k==0x95){ st=d[p+2]|d[p+3]<<8; sp=0; } p+=5; }
      else if(k==0x92) p+=6; else if(k==0x62){p++; break;} else if(k==0x66) p=loop; else { printf("cmd %02x\n",k); return 1; } }
    for(int s=0;s<735&&n<N;s++,n++){
      while(fmt<1){ // un echantillon FM
        INT32 b[2];
        if(st>=0){ size_t i=(size_t)sp; if(i<bank[st].size()) dac=bank[st][i]; else {st=-1; dac=128;} sp+=13300/fsr; }
        int dv=(keep>>5&1)?dac:128; if(dv!=dsent){ OPN2_WriteBuffered(&chip,0,0x2A); OPN2_WriteBuffered(&chip,1,dv); dsent=dv; }
        if(qi<q.size()) for(int z=0;z<2;z++){ OPN2_WriteBuffered(&chip,q[qi].first,q[qi].second); qi++; }
        OPN2_Generate(&chip,b); double l=b[0],r=b[1];
        L=l;R=r; fmt+=44100/fsr; }
      fmt-=1;
      double ps=0; double inc=3579545/16.0/44100;
      for(int ch=0;ch<3;ch++){ double pr=per[ch]?per[ch]:1; cnt[ch]+=inc/pr; if(cnt[ch]>=1){ int t=(int)cnt[ch]; cnt[ch]-=t; if(t&1) out[ch]=-out[ch]; } if((keep>>(6+ch)&1)&&vol[ch]<15) ps+=out[ch]*pow(10,-vol[ch]*.1); }
      { double pr=(per[3]&3)==3?per[2]:(16<<(per[3]&3)); cnt[3]+=inc/pr; while(cnt[3]>=1){ cnt[3]-=1; nout^=1; if(nout){ int fb=(per[3]&4)?((lfsr^(lfsr>>3))&1):(lfsr&1); lfsr=lfsr>>1|fb<<15; } } if((keep>>9&1)&&vol[3]<15) ps+=((lfsr&1)?1:-1)*pow(10,-vol[3]*.1); }
      double a=L*1.0+ps*pg,b2=R*1.0+ps*pg; o[n*2]=(short)fmax(-32767,fmin(32767,a*1.5)); o[n*2+1]=(short)fmax(-32767,fmin(32767,b2*1.5));
    }
  }
  FILE*w=fopen(v[2],"wb"); u32 h[11]={0x46464952,(u32)(36+N*4),0x45564157,0x20746d66,16,0x00020001,44100,44100*4,0x00100004,0x61746164,(u32)(N*4)}; fwrite(h,4,11,w); fwrite(&o[0],4,N,w); fclose(w); return 0; }
