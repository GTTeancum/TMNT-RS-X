/* SPDX-License-Identifier: GPL-3.0-or-later
 * Self-contained synthetic test. No commercial data or Xbox SDK required. */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int check(const uint8_t*,size_t,unsigned,unsigned,int,double*,double*);
static uint32_t noise=0x5ed3u;
static uint8_t roll(void){noise=noise*1664525u+1013904223u;return (uint8_t)(noise>>24);}
static void word(unsigned char*p,unsigned v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
int main(void){double orig,newv;uint64_t total=0;
 for(unsigned w=8;w<=1024;w*=2)for(unsigned h=8;h<=1024;h*=2)for(unsigned n=0;n<2;n++){
  size_t size=w*h/(n?2:1);uint8_t*s=malloc(size);if(!s)return 1;
  for(size_t i=0;i<size;i++)s[i]=roll();
  int bad=check(s,size,w,h,n,&orig,&newv);free(s);if(bad)return 2;total+=w*h;
 }
 for(unsigned sh=3;sh<=9;sh++)for(unsigned bytes=1;bytes<=2;bytes++){
  unsigned w=512,h=512,num=(w*h)>>sh,cols=bytes==1?243:350,bl=1u<<sh,offset=36+num*bytes,size=offset+cols*bl;
  uint8_t*s=calloc(1,size);if(!s)return 1;memcpy(s,"TD01",4);word(s+4,w*h);word(s+8,num);s[12]=sh;s[14]=bytes;
  word(s+16,cols);word(s+20,36);word(s+24,offset);word(s+28,size);
  for(unsigned j=0;j<num;j++){unsigned id=(37*j+19)%(cols-1);s[36+bytes*j]=(uint8_t)id;if(bytes==2)s[37+bytes*j]=(uint8_t)(id>>8);}
  for(unsigned i=offset;i<size;i++)s[i]=(uint8_t)(roll()&127);memset(s+size-bl,255,bl); /* unused dictionary entry must not enter the palette */
  int bad=check(s,size,w,h,2,&orig,&newv);free(s);if(bad)return 3;total+=w*h;
 }
 printf("Passed: all power-of-two source shapes from 8 to 1024, L4/L8 and dictionary layouts; %llu exact bytes, source palette masks and guards.\n",(unsigned long long)total);return 0;
}
