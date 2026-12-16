/* SPDX-License-Identifier: GPL-3.0-or-later
 * One operator-entered literal chord per short clock grant. No script source,
 * route, stage selection, gameplay branch, process/QMP/remote control, or data
 * alteration. Host only. Distinguish consumed polls from actual presents. */
#define _POSIX_C_SOURCE 200809L
#include "manual.h"
#include <3ds.h>
#include <errno.h>
#include <inttypes.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static const struct { const char *name; uint32_t mask; } buttons[]={
 {"A",KEY_A},{"B",KEY_B},{"X",KEY_X},{"Y",KEY_Y},{"Start",KEY_START},{"Back",KEY_SELECT},
 {"Left",KEY_DLEFT},{"Right",KEY_DRIGHT},{"Up",KEY_DUP},{"Down",KEY_DDOWN},
 {"LT",KEY_L},{"RT",KEY_R},{"LB",KEY_ZL},{"RB",KEY_ZR}
};

static pthread_mutex_t timer_mutex=PTHREAD_MUTEX_INITIALIZER;
static uint64_t paused_at,paused_total,poll_count,present_count;
static unsigned remaining;
static uint32_t held;
static bool frozen, initialized;

/* Workers see a continuous clock at the exact release edge; no update takes
 * place while the timer holds. Real platform sleeping/VBlank are untouched. */
uint64_t tmhEffectiveCounter(void){
 pthread_mutex_lock(&timer_mutex);
 uint64_t counter=(frozen?paused_at:tmhRawCounter())-paused_total;
 pthread_mutex_unlock(&timer_mutex);
 return counter;
}
static uint64_t freeze(void){
 pthread_mutex_lock(&timer_mutex);
 paused_at=tmhRawCounter();frozen=true;
 uint64_t counter=paused_at-paused_total;
 pthread_mutex_unlock(&timer_mutex);
 return counter;
}
static void thaw(void){
 pthread_mutex_lock(&timer_mutex);
 paused_total+=tmhRawCounter()-paused_at;frozen=false;
 pthread_mutex_unlock(&timer_mutex);
}

static bool number(const char *p,uint64_t *v){
 if(*p<'0'||*p>'9'||(*p=='0'&&p[1]))return false;
 uint64_t n=0;
 while(*p){
    if(*p<'0'||*p>'9')return false;
    unsigned d=(unsigned)(*p++-'0');
    if(n>(UINT64_MAX-d)/10)return false;
    n=n*10+d;
 }
 *v=n;return true;
}
static bool decode(char *s,uint64_t stamp,unsigned *count,uint32_t *mask){
 /* Single stamped line: "TOKEN 1..120 A+Left", or literal "None". */
 char *n=strchr(s,' ');
 if(!n)return false;
 *n++=0;
 char *keys=strchr(n,' ');
 if(!keys)return false;
 *keys++=0;
 uint64_t token=0,grant=0;
 if(!number(s,&token)||token!=stamp||!number(n,&grant)||!grant||grant>TMH_MAX_POLLS)return false;
 if(!strcmp(keys,"None")){
    *count=(unsigned)grant;*mask=0;return true;
 }
 uint32_t m=0;
 for(char *a=keys;*a;){
    char *b=strchr(a,'+');if(b)*b=0;
    uint32_t bit=0;
    for(unsigned j=0;j<sizeof buttons/sizeof buttons[0];j++)
        if(!strcmp(a,buttons[j].name)){bit=buttons[j].mask;break;}
    if(!bit||(m&bit))return false;
    m|=bit;
    if(!b)break;
    a=b+1;if(!*a)return false;
 }
 if(!m||(m&(KEY_DLEFT|KEY_DRIGHT))==(KEY_DLEFT|KEY_DRIGHT)||
        (m&(KEY_DUP|KEY_DDOWN))==(KEY_DUP|KEY_DDOWN))return false;
 *mask=m;*count=(unsigned)grant;return true;
}

bool tmhInputBoundary(uint32_t *mask,const char *context,unsigned native_frame){
 if(!initialized){
    initialized=true;
    if(!isatty(STDIN_FILENO)){fprintf(stderr,"TMCLOCK|fault|literal terminal required\n");return false;}
    struct termios s;
    if(tcgetattr(STDIN_FILENO,&s)||!(s.c_lflag&ICANON)){
        fprintf(stderr,"TMCLOCK|fault|canonical terminal required\n");return false;
    }
 }
 if(!remaining){
    uint64_t fixed=freeze(),stamp;
    for(;;){
        /* Do not admit a line queued during a previous grant. A receipt
           token binds the literal action to the observation now visible. */
        if(tcflush(STDIN_FILENO,TCIFLUSH))return false;
        stamp=tmhRawCounter();
        fprintf(stderr,"TMCLOCK|ready|token=%" PRIu64 "|poll=%" PRIu64 "|present=%" PRIu64
                       "|native_frame=%u|clock=%" PRIu64 "|context=%s\n",
                       stamp,poll_count,present_count,native_frame,fixed,context);
        fflush(stderr);
        char line[96];
        struct pollfd p={.fd=STDIN_FILENO,.events=POLLIN};
        int r;
        do{r=poll(&p,1,-1);}while(r<0&&errno==EINTR);
        if(r!=1||!(p.revents&POLLIN)||p.revents&(POLLERR|POLLNVAL))return false;
        ssize_t len;
        do{len=read(STDIN_FILENO,line,sizeof line);}while(len<0&&errno==EINTR);
        if(len<=0)return false;
        if((size_t)len<sizeof line&&line[len-1]=='\n'&&!memchr(line,'\0',(size_t)len)&&
           !memchr(line,'\n',(size_t)len-1)){
            line[len-1]=0;
            if(!strcmp(line,"Quit")){
                fprintf(stderr,"TMCLOCK|close|poll=%" PRIu64 "|present=%" PRIu64 "\n",poll_count,present_count);
                return false; /* caller exits at the boundary, no trailing tick */
            }
            if(decode(line,stamp,&remaining,&held))break;
        }
        fprintf(stderr,"TMCLOCK|reject|poll=%" PRIu64 "|present=%" PRIu64 "\n",poll_count,present_count);
    }
    uint64_t observed=tmhEffectiveCounter();
    if(fixed!=observed)return false;
    fprintf(stderr,"TMCLOCK|grant|token=%" PRIu64 "|poll=%" PRIu64 "|count=%u|mask=%" PRIu32
                   "|clock=%" PRIu64 "|held_raw=%" PRIu64 "\n",
                   stamp,poll_count,remaining,held,observed,tmhRawCounter()-paused_at);
    fflush(stderr);
    thaw();
 }
 *mask=held;
 ++poll_count;--remaining;
 return true;
}
void tmhObservedPresent(void){++present_count;}
