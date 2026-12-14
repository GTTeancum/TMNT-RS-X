/* GPL-3.0-or-later. 80386+ integer-only memory services for original Xbox.
   The SDK debug archive implements these using an unoptimized byte loop. All
   authored game/SDL calls retain their standard function signatures and
   memory layout. REP writes only the bytes requested: no reads past a page.
*/
#include <stddef.h>
#include <stdint.h>
#ifndef TMNX_COPY_NAME
#define TMNX_COPY_NAME(x) x
#endif
static inline void stream_copy(unsigned char *d,const unsigned char *s,size_t n) {
    size_t words=n/4, tail=n%4;
    __asm__ volatile("cld; rep movsl" : "+D"(d), "+S"(s), "+c"(words) : : "cc","memory");
    __asm__ volatile("rep movsb" : "+D"(d), "+S"(s), "+c"(tail) : : "cc","memory");
}
void *TMNX_COPY_NAME(memcpy)(void *dst,const void *src,size_t n) {
    stream_copy((unsigned char *)dst,(const unsigned char *)src,n); return dst;
}
void *TMNX_COPY_NAME(memset)(void *dst,int val,size_t n) {
    unsigned char *d=(unsigned char *)dst;
    size_t words=n/4,tail=n%4;
    unsigned fill=(unsigned)(unsigned char)val*0x01010101u;
    __asm__ volatile("cld; rep stosl" : "+D"(d),"+c"(words):"a"(fill):"cc","memory");
    __asm__ volatile("rep stosb" : "+D"(d),"+c"(tail):"a"(fill):"cc","memory");
    return dst;
}
void *TMNX_COPY_NAME(memmove)(void *dst,const void *src,size_t n) {
    unsigned char *d=dst; const unsigned char *s=src;
    if (!n || d==s) return dst;
    if ((uintptr_t)d<(uintptr_t)s || (uintptr_t)d-(uintptr_t)s>=n) stream_copy(d,s,n);
    else {
        d+=n-1;s+=n-1;
        /* DF is restored in this one assembly block, as the Xbox C ABI requires. */
        __asm__ volatile("std; rep movsb; cld" : "+D"(d),"+S"(s),"+c"(n)::"cc","memory");
    }
    return dst;
}
