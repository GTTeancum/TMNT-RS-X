/* SPDX-License-Identifier: GPL-3.0-or-later
 * Bounded transport for optional, untimed recording. Charges worst-case
 * bytes attempted, even when an output sink reports a partial write. */
#ifndef TMNX_CAPTURE_BUDGET_H
#define TMNX_CAPTURE_BUDGET_H
#include <stdbool.h>
#include <stdint.h>
enum {
 TC_FILE_CAP=32u*1024u*1024u,TC_RUN_CAP=12u*TC_FILE_CAP,TC_DISK_RESERVE=16u*1024u*1024u
};
enum TcReason {
 TC_OK,TC_DISK_UNKNOWN,TC_DISK_RESERVE_LOW,TC_OPEN_FAILED,TC_FILE_LIMIT,TC_RUN_LIMIT,
 TC_WRITE_FAILED,TC_FINAL_STATE,TC_CLOSE_FAILED,TC_GEOMETRY,TC_SOURCE
};
typedef struct { uint32_t file,charged,emitted;enum TcReason why; } TcBudget;
static inline void tcReject(TcBudget *b,enum TcReason why){if(!b->why)b->why=why;}
static inline void tcBegin(TcBudget *b){ b->file=b->emitted=0;b->why=TC_OK; }
static inline bool tcRoom(TcBudget *b,bool observed,uint64_t free,unsigned parts){
 if(!observed){tcReject(b,TC_DISK_UNKNOWN);return false;}
 if(!parts||parts>4||b->charged>TC_RUN_CAP||(uint64_t)parts*TC_FILE_CAP>TC_RUN_CAP-b->charged){
    tcReject(b,TC_RUN_LIMIT);return false;
 }
 if(free<TC_DISK_RESERVE+(uint64_t)parts*TC_FILE_CAP){
    tcReject(b,TC_DISK_RESERVE_LOW);return false;
 }
 return b->why==TC_OK;
}
static inline bool tcCharge(TcBudget *b,uint32_t n){
 if(b->why)return false;
 if(!n)return true;
 if(b->file>TC_FILE_CAP||n>TC_FILE_CAP-b->file){tcReject(b,TC_FILE_LIMIT);return false;}
 if(b->charged>TC_RUN_CAP||n>TC_RUN_CAP-b->charged){tcReject(b,TC_RUN_LIMIT);return false;}
 b->file+=n;b->charged+=n;return true;
}
static inline void tcWrote(TcBudget *b,uint32_t n,bool complete){
 if(!complete||b->emitted>b->file||n>b->file-b->emitted){
   tcReject(b,TC_WRITE_FAILED);return;
 }
 b->emitted+=n;
}
static inline bool tcClose(TcBudget *b,bool flushed,bool closed,bool validFooter){
 if(!validFooter)tcReject(b,TC_FINAL_STATE);
 if(!flushed||!closed)tcReject(b,TC_CLOSE_FAILED);
 if(b->emitted!=b->file)tcReject(b,TC_WRITE_FAILED);
 return b->why==TC_OK;
}
#endif
