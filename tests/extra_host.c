/* see tests/extra_host.py */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#define FSKRX_RAW 32u
#include "dec.h"
#include "sat.h"
int main(void){
 // encode as MDC1200 does, from its published description
 uint8_t d[14]={0x01,0x80,0x12,0x34}; uint16_t c=0;
 for(int i=0;i<4;i++){uint8_t by=d[i];for(int j=0;j<8;j++){unsigned bit=(c>>15&1)^(by>>j&1);c=(uint16_t)(c<<1);if(bit)c^=0x1021;}}
 uint16_t f=0;for(int i=0;i<16;i++)if(c>>i&1)f|=(uint16_t)(1<<(15-i));f^=0xffff;d[4]=f&255;d[5]=f>>8;d[6]=0;
 uint8_t csr[7]={0};for(int i=0;i<7;i++){for(int j=0;j<8;j++){for(int k=6;k>0;k--)csr[k]=csr[k-1];csr[0]=d[i]>>j&1;d[i+7]|=(uint8_t)(((csr[0]+csr[2]+csr[5]+csr[6])&1)<<j);}}
 uint8_t l[112];int k=0,m=0;for(int i=0;i<14;i++)for(int j=0;j<8;j++){l[k]=d[i]>>j&1;k+=16;if(k>111)k=++m;}
 int bad=0;
 for(int how=0;how<8;how++){uint16_t w[7]={0};uint8_t prev=1;for(int i=0;i<112;i++){int t=l[i]^prev;prev=l[i];if(how>>2&1)t^=1;int a=i%16;if(how&1)a^=8;if(how&2)a^=7;w[i/16]|=(uint16_t)(t<<(15-a));}
  uint8_t o[7];bool ok=decode(w,how,o)&&!memcmp(o,d,6);int others=0;for(int h=0;h<8;h++)if(h!=how&&decode(w,h,o))others++;w[2]^=0x10;bool b2=decode(w,how,o);printf("%d ok=%d others=%d damaged=%d\n",how,ok,others,b2);bad|=!ok||others;}
 uint32_t x=0x092A446F,e=x^(x>>1|1u<<31);printf("%08X %d\n",e,bad);
 for (s_sat = 0; s_sat < SATS; s_sat++)
  for (s_el = 10; s_el <= 90; s_el += 5) {
   float nr, w, hp = half_pass(&nr, &w);
   for (float t = -hp; t <= hp; t += hp / 4) {
    int el;
    int32_t s = shift(t, nr, w, &el);
    printf("SAT %u %u %u %f %f %d %d\n", (unsigned)SAT[s_sat].down, SAT[s_sat].km, s_el, (double)t, (double)hp, el, (int)s);
   }
  }
 return bad;}
