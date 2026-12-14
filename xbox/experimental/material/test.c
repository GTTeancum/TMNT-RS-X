#include <assert.h>
#include <stdio.h>
#include "fractional.h"
int main(void){
  unsigned pixels=0;
  uint32_t col[256];WFrac m={0};
  for(unsigned i=0;i<256;i++){col[i]=(i<<24)|(i*0x010101u);if(i&&i!=255)wfPut(&m,i);}
  for(unsigned f=0;f<3;f++)for(unsigned ref=0;ref<256;ref++){
    WFrac good=wfFilter(col,&m,f,ref);
    for(unsigned i=0;i<256;i++){
      assert(wfHas(&good,i)==(i>0&&i<255&&(!f||(f==1?i>=ref:i>ref))));
      pixels++;
    }
  }
  assert(!wfAny(&(WFrac){0}));assert(wfAny(&m));
  assert(wfContainsValue(&m,col,col[128])&&!wfContainsValue(&m,col,col[255]));
  const unsigned x[]={6,4,5,9,2,1},y[]={0,3,4,5,7};
  WCrop r=wfBounds(x,6,y,5,16,8);
  assert(r.x0==0&&r.x1==10&&r.y0==0&&r.y1==7);
  r=wfBounds(y,5,x,6,8,16);
  assert(r.x0==0&&r.x1==7&&r.y0==0&&r.y1==10);
  printf("PASS %u all-alpha-test entries and clipped/swapped bounds\n",pixels);
}
