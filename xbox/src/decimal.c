#include "decimal.h"
#include <string.h>
#include <errno.h>
#include <limits.h>
#define NW 146
#define KEEP 800
typedef struct Nb{int n;uint32_t v[NW];} Nb;
static void init(Nb*a,uint32_t x){a->n=1;a->v[0]=x;}
static int bitlen(const Nb*a){uint32_t u=a->v[a->n-1];int n=(a->n-1)*32;while(u){u>>=1;n++;}return n;}
static int cmp(const Nb*a,const Nb*b){if(a->n!=b->n)return a->n>b->n?1:-1;for(int i=a->n-1;i>=0;i--)if(a->v[i]!=b->v[i])return a->v[i]>b->v[i]?1:-1;return 0;}
static void minus(Nb*a,const Nb*b){uint64_t carry=0;for(int i=0;i<a->n;i++){uint64_t t=(i<b->n?b->v[i]:0)+carry;uint32_t prev=a->v[i];a->v[i]=prev-(uint32_t)t;carry=prev<t;}while(a->n>1&&!a->v[a->n-1])a->n--;}
static int mul(Nb*a,unsigned k,unsigned x){uint64_t c=x;for(int i=0;i<a->n;i++){uint64_t t=(uint64_t)a->v[i]*k+c;a->v[i]=(uint32_t)t;c=t>>32;}if(c){if(a->n>=NW)return 0;a->v[a->n++]=(uint32_t)c;}return 1;}
static int shl(Nb*a,int n){int w=n/32,b=n%32;if(a->n+w+(b?1:0)>NW)return 0;if(w){for(int i=a->n-1;i>=0;i--)a->v[i+w]=a->v[i];memset(a->v,0,w*sizeof *a->v);a->n+=w;}if(b){uint32_t c=0;for(int i=w;i<a->n;i++){uint32_t t=a->v[i];a->v[i]=(t<<b)|c;c=t>>(32-b);}if(c)a->v[a->n++]=c;}return 1;}
static void cpy(Nb*a,const Nb*b){a->n=b->n;memcpy(a->v,b->v,sizeof *a->v*b->n);}
static int lower(int c){return c>='A'&&c<='Z'?c+32:c;}
static int has(const char*p,const char*w){int i=0;for(;w[i];i++)if(!p[i]||lower((unsigned char)p[i])!=w[i])return 0;return 1;}
static int dg(int c,int radix){if(c>='0'&&c<='9')return c-'0';c=lower(c);return radix==16&&c>='a'&&c<='f'?c-'a'+10:-1;}
static uint64_t parse(const char*start,char**end,int prec,int ebits){
 const char*s=start;int bias=(1<<(ebits-1))-1;int emin=1-bias,emax=bias;
 uint64_t es=((uint64_t)((1<<ebits)-1))<<(prec-1),sign=0,hidden=UINT64_C(1)<<(prec-1);
 if(end)*end=(char*)start;
 while(*s==' '||(*s>='\t'&&*s<='\r'))s++;
 if(*s=='+'||*s=='-'){if(*s=='-')sign=UINT64_C(1)<<(ebits+prec-1);s++;}
 if(has(s,"inf")){s+=3;if(has(s,"inity"))s+=5;if(end)*end=(char*)s;return sign|es;}
 if(has(s,"nan")){s+=3;if(*s=='('){const char*t=s+1;while(dg(*t,16)>=0||*t=='_'||(lower(*t)>='g'&&lower(*t)<='z'))t++;if(*t==')')s=t+1;}if(end)*end=(char*)s;return sign|es|(hidden>>1);}
 int radix=10;if(s[0]=='0'&&lower(s[1])=='x'&&(dg(s[2],16)>=0||(s[2]=='.'&&dg(s[3],16)>=0))){radix=16;s+=2;}
 Nb n,d,alt;init(&n,0);init(&d,1);
 int keep=0,sticky=0,any=0,dot=0,digit,ever=0;int64_t frac=0,dropped=0;
 while(1){if(*s=='.'&&!dot){dot=1;s++;continue;}digit=dg((unsigned char)*s,radix);if(digit<0)break;any=1;if(dot)frac++;if(digit||ever){ever=1;if(keep<KEEP){if(!mul(&n,radix,(unsigned)digit))return 0;keep++;}else{dropped++;sticky|=digit!=0;}}s++;}
 if(!any)return 0;
 int64_t ex=0;if(lower(*s)==(radix==16?'p':'e')){const char*p=s+1;int sg=1;if(*p=='+'||*p=='-'){if(*p=='-')sg=-1;p++;}if(dg(*p,10)>=0){while(dg(*p,10)>=0){if(ex<INT64_C(5000000000))ex=ex*10+(*p-'0');p++;}ex*=sg;s=p;}}
 if(end)*end=(char*)s;
 if(!ever)return sign;
 int64_t pow=ex+(dropped-frac)*(radix==16?4:1);
 int64_t order=(radix==16?bitlen(&n)-1:keep-1)+pow;
 if(order>(radix==16?emax:((prec==53)?309:39))){errno=ERANGE;return sign|es;}
 if(order<(radix==16?(emin-prec-1):((prec==53)?-325:-47))){errno=ERANGE;return sign;}
 if(radix==16){if(!shl(pow>0?&n:&d,(int)(pow>0?pow:-pow)))return 0;}
 else{Nb*t=pow>0?&n:&d;for(int i=0;i<(pow>0?pow:-pow);++i)if(!mul(t,10,0))return 0;}
 int k=bitlen(&n)-bitlen(&d),exp=k;
 if(k>=0){cpy(&alt,&d);if(!shl(&alt,k))return 0;if(cmp(&n,&alt)<0)exp--;}
 else{cpy(&alt,&n);if(!shl(&alt,-k))return 0;if(cmp(&alt,&d)<0)exp--;}
 if(exp>emax){errno=ERANGE;return sign|es;}if(exp<emin)exp=emin;
 int scale=(prec-1)-exp;
 if(!shl(scale>=0?&n:&d,scale>=0?scale:-scale))return 0;
 uint64_t q=0;for(int i=bitlen(&n)-bitlen(&d);i>=0;i--){cpy(&alt,&d);if(!shl(&alt,i))return 0;if(cmp(&n,&alt)>=0){minus(&n,&alt);q|=UINT64_C(1)<<i;}}
 if(!shl(&n,1))return 0;int half=cmp(&n,&d);
 if(half>0||(half==0&&(sticky||(q&1))))q++;
 if(q==2*hidden){q>>=1;if(++exp>emax){errno=ERANGE;return sign|es;}}
 if(q<hidden){if(!q)errno=ERANGE;return sign|q;}
 return sign|((uint64_t)(exp+bias)<<(prec-1))|(q-hidden);
}
double tmnx_strtod(const char*s,char**e){union{uint64_t u;double d;}v;v.u=parse(s,e,53,11);return v.d;}
float tmnx_strtof(const char*s,char**e){union{uint32_t u;float f;}v;v.u=(uint32_t)parse(s,e,24,8);return v.f;}
