/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "capture-budget.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 TcBudget b={0};tcBegin(&b);
 assert(!tcRoom(&b,false,UINT64_MAX,1)&&b.why==TC_DISK_UNKNOWN);
 tcBegin(&b);assert(!tcRoom(&b,true,TC_DISK_RESERVE+4ull*TC_FILE_CAP-1,4)&&b.why==TC_DISK_RESERVE_LOW);
 tcBegin(&b);assert(tcRoom(&b,true,TC_DISK_RESERVE+4ull*TC_FILE_CAP,4));
 assert(tcCharge(&b,TC_FILE_CAP));tcWrote(&b,TC_FILE_CAP,true);
 assert(tcClose(&b,true,true,true)&&b.charged==TC_FILE_CAP);
 assert(!tcCharge(&b,1)&&b.why==TC_FILE_LIMIT&&b.charged==TC_FILE_CAP);
 tcBegin(&b);assert(tcCharge(&b,4096));tcWrote(&b,4096,false);
 assert(!tcClose(&b,true,false,false)&&b.why==TC_WRITE_FAILED&&b.charged==TC_FILE_CAP+4096);
 tcBegin(&b);assert(tcCharge(&b,100));tcWrote(&b,100,true);
 assert(!tcClose(&b,false,true,true)&&b.why==TC_CLOSE_FAILED);
 tcBegin(&b);assert(tcCharge(&b,100));tcWrote(&b,100,true);
 assert(!tcClose(&b,true,true,false)&&b.why==TC_FINAL_STATE);
 tcBegin(&b);b.charged=TC_RUN_CAP-3;assert(!tcCharge(&b,4)&&b.why==TC_RUN_LIMIT);
 tcBegin(&b);b.charged=TC_RUN_CAP;assert(!tcRoom(&b,true,UINT64_MAX,1)&&b.why==TC_RUN_LIMIT);
 tcBegin(&b);b.charged=0;assert(!tcCharge(&b,UINT32_MAX)&&!b.file&&b.why==TC_FILE_LIMIT);
 puts("Exact file/run cap, unknown and near-full disk, partial writes, close/flush, malformed footer and first reason tested");
}
