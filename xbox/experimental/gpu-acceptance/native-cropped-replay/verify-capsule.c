/* SPDX-License-Identifier: GPL-3.0-or-later
 * Independent host capsule structure and pixel shadow. Not native proof. */
#include "replay-wire.h"
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <limits.h>
typedef struct {
    uint32_t tex,pal,mask,aFunc,aRef,zFunc,z24;
    float x0,y0,x1,y1,u0,v0,u1,v1;
} Draw;
_Static_assert(sizeof(Draw)==60,"model ABI");
typedef struct {PrTexture t;uint8_t *data;} Sheet;
static Sheet sheet[PR_TEX];
static Draw cmd[PR_DRAWS];
static uint32_t palette[PR_PAL][256],cv[PR_PIXELS],dv[PR_PIXELS],expected[PR_PIXELS],expectedZ[PR_PIXELS];
static bool rd(FILE *f,void *v,size_t n){return fread(v,1,n,f)==n;}
static unsigned axis(unsigned q,unsigned a,unsigned b,bool y){
    unsigned pos=0,value=0;
    for(unsigned bit=1;bit<a||bit<b;bit*=2){
        if(bit<a){if(!y&&(q&bit))value|=1u<<pos;pos++;}
        if(bit<b){if(y&&(q&bit))value|=1u<<pos;pos++;}
    }
    return value;
}
static unsigned idx(double p,unsigned n){
    double v=p*n;
    return v<=0?0:v>=n?n-1u:(unsigned)v;
}
static bool pass(unsigned func,unsigned v,unsigned ref){return func==0||(func==1?v>=ref:v>ref);}
static uint32_t blend(uint32_t c,uint32_t d,bool pre){
    const unsigned a=c>>24,b=255u-a;
    uint32_t out=0;
    for(unsigned j=0;j<4;j++){
        unsigned s=(c>>(8*j))&255u,t=(d>>(8*j))&255u;
        const unsigned u=(pre?s:(s*a+127)/255)+(t*b+127)/255;
        out|=(u>255?255:u)<<(j*8);
    }
    return out;
}
static unsigned word(unsigned p,unsigned k){return (p>>(8*k))&255u;}
static bool power(unsigned x){return x>=8&&x<=1024&&!(x&(x-1u));}
static bool frame(FILE*f,unsigned role,unsigned n,unsigned prev,unsigned*next,bool*passOpt){
    PrFrame h;if(!rd(f,&h,sizeof h)||!h.frame||(n&&h.frame!=prev+1u)||
       h.draws<1||h.draws>PR_DRAWS||h.palettes>PR_PAL||h.textures<1||h.textures>PR_TEX||h.d24>0xffffffu||
       !rd(f,cmd,h.draws*sizeof cmd[0])||!rd(f,palette,h.palettes*sizeof palette[0]))return false;
    unsigned bytes=0;
    for(unsigned k=0;k<h.textures;k++){
        PrTexture*t=&sheet[k].t;
        if(!rd(f,t,sizeof *t)||!t->id||!power(t->w)||!power(t->h)||(t->fmt!=0x0b&&t->fmt!=0x19)||
           t->bytes!=t->w*t->h||t->bytes>PR_TEXTURE_MAX)return false;
        for(unsigned z=0;z<k;z++)if(sheet[z].t.id==t->id)return false;
        if(!(sheet[k].data=malloc(t->bytes))||!rd(f,sheet[k].data,t->bytes)||crc32(0,sheet[k].data,t->bytes)!=t->crc)return false;
        bytes+=(t->bytes+4095u)&~4095u;
    }
    if(bytes>PR_CAP||!rd(f,expected,sizeof expected)||!rd(f,expectedZ,sizeof expectedZ)||
       crc32(0,(const void*)expected,sizeof expected)!=h.expected_crc||
       crc32(0,(const void*)expectedZ,sizeof expectedZ)!=h.expected_depth_crc)return false;
    for(unsigned i=0;i<PR_PIXELS;i++){cv[i]=h.argb;dv[i]=h.d24;}
    for(unsigned k=0;k<h.draws;k++){
        const Draw*d=cmd+k;unsigned sheetId=0;
        while(sheetId<h.textures&&sheet[sheetId].t.id!=d->tex)sheetId++;
        if(sheetId==h.textures||!(d->mask&3)||d->mask&~15u||d->z24>0xffffffu||d->zFunc>2||d->aFunc>2||d->aRef>255||
           !(d->x0>=0&&d->x1<=400&&d->x0<d->x1&&d->y0>=0&&d->y1<=240&&d->y0<d->y1)||
           !isfinite(d->u0)||!isfinite(d->u1)||!isfinite(d->v0)||!isfinite(d->v1))return false;
        const Sheet*t=sheet+sheetId;
        if(t->t.fmt==0x0b&&d->pal>=h.palettes)return false;
        for(unsigned y=(unsigned)d->y0;y<(unsigned)d->y1;y++)for(unsigned x=(unsigned)d->x0;x<(unsigned)d->x1;x++){
            double u=d->u0+((double)d->u1-d->u0)*(x+.5-d->x0)/((double)d->x1-d->x0);
            double v=d->v0+((double)d->v1-d->v0)*(y+.5-d->y0)/((double)d->y1-d->y0);
            if(d->mask&4){const double p=u;u=v;v=p;}
            const unsigned tx=idx(u,t->t.w),ty=idx(v,t->t.h);
            const unsigned at=axis(tx,t->t.w,t->t.h,false)|axis(ty,t->t.w,t->t.h,true);
            const uint32_t src=t->t.fmt==0x19?(uint32_t)t->data[at]<<24:palette[d->pal][t->data[at]];
            unsigned off=y*400+x;
            if(!pass(d->aFunc,src>>24,d->aRef)||!pass(d->zFunc,d->z24,dv[off]))continue;
            if(d->mask&2)dv[off]=d->z24;
            if(d->mask&1)cv[off]=blend(src,cv[off],(d->mask&8u)!=0);
        }
    }
    unsigned range[3]={0},depth=0,alpha=0,rgb=0,bad=0;
    for(unsigned i=0;i<PR_PIXELS;i++){
        const uint32_t q=cv[i],z=expected[i],p=(q&0xff00ff00u)|((q>>16)&255u)|((q&255u)<<16);
        depth+=dv[i]!=expectedZ[i];alpha+=(p>>24)!=(z>>24);
        bool any=false,beyond=false;
        for(unsigned k=0;k<3;k++){
            unsigned a=word(p,k),b=word(z,k),v=a>b?a-b:b-a;
            if(v>range[k])range[k]=v;
            any|=v!=0;beyond|=v>(role==2?1u:0u);
        }
        rgb+=any;bad+=beyond;
    }
    printf("role=%u frame=%u draws=%u palettes=%u pixelsRGB=%u out=%u max=%u,%u,%u alpha=%u depth=%u\n",
           role,h.frame,h.draws,h.palettes,rgb,bad,range[0],range[1],range[2],alpha,depth);
    *next=h.frame;*passOpt=*passOpt&&!alpha&&!depth&&!bad;
    for(unsigned k=0;k<h.textures;k++){free(sheet[k].data);sheet[k]=(Sheet){0};}
    return true;
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    FILE*f=fopen(argv[1],"rb");if(!f)return 3;
    PrHeader h;if(!rd(f,&h,sizeof h)||h.magic!=PR_MAGIC||h.version!=PR_VERSION||h.frames!=PR_FRAMES||
       (h.role!=2&&h.role!=3))return 4;
    PrPair pair;
    if(!rd(f,&pair,sizeof pair))return 4;
    bool bound=false;for(unsigned i=0;i<sizeof pair.tag;i++)bound|=pair.tag[i]!=0;
    if(!bound)return 4;
    unsigned last=0;bool exact=true;
    for(unsigned n=0;n<h.frames;n++)if(!frame(f,h.role,n,last,&last,&exact))return 5;
    if(fgetc(f)!=EOF||ferror(f)||fclose(f))return 6;
    return exact?0:7;
}
