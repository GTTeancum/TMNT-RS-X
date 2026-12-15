/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "code/render/fifo-budget.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
int main(void){
 unsigned max=NvfWords-NvfGuard,checks=0;
 assert(NvfBytes==128u*1024u && NvfWords==NvfBytes/sizeof(uint32_t) && NvfGuard>=1u);
 assert(!nvfBound(NvfMax+1u) && !nvfBound(UINT_MAX));
 for(unsigned n=0;n<=NvfMax;n++){
  unsigned need=nvfBound(n);assert(need && need<max && (!n || need>=nvfBound(n-1u)));
  for(unsigned head=0;head<=NvfWords;head++){
   bool expected=(uint64_t)head+need>max;assert(nvfWrap(head,need)==expected);checks++;
  }
  assert(nvfWrap(UINT_MAX,need));
 }
 assert(nvfWrap(0,0)&&nvfWrap(1,UINT_MAX));
 printf("Checked %u command-count/cursor combinations and out-of-range cases.\n",checks);return 0;
}
