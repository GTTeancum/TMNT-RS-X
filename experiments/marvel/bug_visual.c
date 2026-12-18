/* Bounds-checked reader and software blitter for private MVE1 sprite slices.
 * No animation, attack or timing authority is assigned to this art data. */
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum { BUG_BASE_PAGES=27, BUG_TOTAL_PAGES=32, BUG_VISUAL_ROWS=11,
       BUG_VISUAL_BYTES=232, BUG_MAX_SIDE=160 };

typedef struct MarvelBugPage {
    const uint8_t *rgba;
    unsigned width,height;
} MarvelBugPage;

typedef struct MarvelBugSlice {
    unsigned page,x,y,w,h;
    int pivot_x,pivot_y;
    float duration;
} MarvelBugSlice;

typedef struct MarvelBugArt {
    MarvelBugSlice rows[BUG_VISUAL_ROWS];
} MarvelBugArt;

static unsigned bug_u16(const uint8_t *p)
{
    return (unsigned)p[0] | (unsigned)p[1]<<8;
}

static int bug_s16(const uint8_t *p)
{
    unsigned u=bug_u16(p);
    return u<32768 ? (int)u : (int)u-65536;
}

static float bug_f32(const uint8_t *p)
{
    uint32_t v=(uint32_t)bug_u16(p) | (uint32_t)bug_u16(p+2)<<16;
    float f;
    memcpy(&f,&v,sizeof f);
    return f;
}

static bool slice_fits(MarvelBugSlice s, MarvelBugPage p)
{
    return p.rgba && p.width && p.height && p.width<=BUG_MAX_SIDE && p.height<=BUG_MAX_SIDE &&
        s.w && s.h && s.x<p.width && s.y<p.height && s.w<=p.width-s.x && s.h<=p.height-s.y;
}

bool marvel_bug_art_read(MarvelBugArt *out, const uint8_t *buf, size_t n,
        const MarvelBugPage *pages, size_t count)
{
    if (!out || !buf || n!=BUG_VISUAL_BYTES || !pages || count!=BUG_TOTAL_PAGES ||
        memcmp(buf,"MVE1",4) || bug_u16(buf+4)!=2 || bug_u16(buf+6)!=3 ||
        bug_u16(buf+8)!=6 || bug_u16(buf+10)!=0)
        return false;
    MarvelBugArt art;
    for (unsigned i=0;i<BUG_VISUAL_ROWS;++i) {
        const uint8_t *r=buf+12+20*i;
        MarvelBugSlice s={bug_u16(r),bug_u16(r+2),bug_u16(r+4),bug_u16(r+6),bug_u16(r+8),
                         bug_s16(r+12),bug_s16(r+14),bug_f32(r+16)};
        if (s.page<BUG_BASE_PAGES || s.page>=BUG_TOTAL_PAGES || bug_u16(r+10)!=0 ||
            !isfinite(s.duration) || s.duration<=0 || s.duration>4 || !slice_fits(s,pages[s.page]))
            return false;
        art.rows[i]=s;
    }
    *out=art;
    return true;
}

/* The flipped X pivot uses the slice width. Source rows still use the
 * backing page stride. Transparent pixels leave the background untouched. */
bool marvel_bug_art_draw(uint32_t *fb, unsigned w, unsigned h,
        const MarvelBugPage *pages, size_t count, const MarvelBugArt *art,
        unsigned row, int actor_x, int actor_y, bool flip)
{
    if (!fb || !w || !h || w>4096 || h>4096 || !pages || count!=BUG_TOTAL_PAGES ||
        !art || row>=BUG_VISUAL_ROWS)
        return false;
    MarvelBugSlice s=art->rows[row];
    if (s.page<BUG_BASE_PAGES || s.page>=BUG_TOTAL_PAGES || !slice_fits(s,pages[s.page]))
        return false;
    MarvelBugPage p=pages[s.page];
    const int64_t left=(int64_t)actor_x+(flip ? -(int64_t)s.pivot_x-s.w : (int64_t)s.pivot_x);
    const int64_t top=(int64_t)actor_y+s.pivot_y;
    for (unsigned j=0;j<s.h;++j) {
        int64_t dy=top+j;
        if (dy<0 || dy>=h)
            continue;
        for (unsigned i=0;i<s.w;++i) {
            int64_t dx=left+i;
            if (dx<0 || dx>=w)
                continue;
            const unsigned col=s.x+(flip ? s.w-1-i : i);
            const uint8_t *v=p.rgba+4*((s.y+j)*p.width+col);
            if (v[3])
                fb[(size_t)dy*w+(size_t)dx]=0xff000000u | (uint32_t)v[0]<<16 |
                    (uint32_t)v[1]<<8 | (uint32_t)v[2];
        }
    }
    return true;
}

#ifdef MARVEL_BUG_VISUAL_TEST
#include <stdio.h>
#include <stdlib.h>
#define VERIFY(x) do { if (!(x)) { fprintf(stderr,"Bug visual failed at %d\n",__LINE__); return EXIT_FAILURE; } } while (0)
int main(void)
{
    uint8_t buf[BUG_VISUAL_BYTES]={0};
    memcpy(buf,"MVE1",4);
    buf[4]=2;buf[6]=3;buf[8]=6;
    for (unsigned i=0;i<BUG_VISUAL_ROWS;++i) {
        uint8_t *r=buf+12+20*i;
        r[0]=27;r[2]=1;r[6]=2;r[8]=1;
        r[12]=255;r[13]=255; /* x pivot -1 */
        r[19]=0x3f; /* f32 0.5 */
    }
    uint8_t pixels[]={0,0,255,255, 255,0,0,255, 0,255,0,255, 255,255,255,255};
    MarvelBugPage pages[BUG_TOTAL_PAGES]={{0}};
    pages[27]=(MarvelBugPage){pixels,4,1};
    MarvelBugArt art={0};
    VERIFY(marvel_bug_art_read(&art,buf,sizeof buf,pages,BUG_TOTAL_PAGES));
    VERIFY(!marvel_bug_art_read(&art,buf,sizeof buf-1,pages,BUG_TOTAL_PAGES));
    VERIFY(!marvel_bug_art_read(&art,buf,sizeof buf,pages,BUG_TOTAL_PAGES-1));
    buf[12]=26;
    VERIFY(!marvel_bug_art_read(&art,buf,sizeof buf,pages,BUG_TOTAL_PAGES));
    buf[12]=27;buf[14]=3;
    VERIFY(!marvel_bug_art_read(&art,buf,sizeof buf,pages,BUG_TOTAL_PAGES));
    uint32_t guarded[6]={17,0,0,0,0,19};
    VERIFY(marvel_bug_art_draw(guarded+1,4,1,pages,BUG_TOTAL_PAGES,&art,0,2,0,false));
    VERIFY(guarded[2]==0xffff0000u && guarded[3]==0xff00ff00u);
    VERIFY(marvel_bug_art_draw(guarded+1,4,1,pages,BUG_TOTAL_PAGES,&art,0,2,0,true));
    VERIFY(guarded[2]==0xff00ff00u && guarded[3]==0xffff0000u);
    pixels[7]=0;
    VERIFY(marvel_bug_art_draw(guarded+1,4,1,pages,BUG_TOTAL_PAGES,&art,0,0,0,true));
    VERIFY(guarded[0]==17 && guarded[5]==19 && guarded[1]==0);
    VERIFY(marvel_bug_art_draw(guarded+1,4,1,pages,BUG_TOTAL_PAGES,&art,0,INT_MIN,0,true));
    VERIFY(guarded[0]==17 && guarded[5]==19);
    puts("PASS: Bug visual validates slices and clips both facings without guard writes.");
    return EXIT_SUCCESS;
}
#endif
