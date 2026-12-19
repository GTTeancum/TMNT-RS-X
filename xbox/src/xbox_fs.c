/* File and heap services only. Original save/restore format and game reads remain upstream. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#include "../compat/malloc.h"
#include <windows.h>
#include <nxdk/mount.h>
#include <xboxkrnl/xboxkrnl.h>
#include "tmnx_assets.h"
#define MAX_GPATH 512
/* Local testing only. Do not assign the diagnostic save ID to a retail port. */
#define TMNX_DIAG_SLOT "544D4E01"
static bool have_save;
static bool ensuredir(const char*p){DWORD a=GetFileAttributesA(p); if(a!=INVALID_FILE_ATTRIBUTES)return (a&FILE_ATTRIBUTE_DIRECTORY)!=0; return CreateDirectoryA(p,NULL)!=0;}
int tmnxFsStart(void){
    if(!nxIsDriveMounted('E')&&!nxMountDrive('E',"\\Device\\Harddisk0\\Partition1"))return -1;
    /* Refuse to overwrite or repoint an already mounted save slot. */
    if(nxIsDriveMounted('U')||!ensuredir("E:\\UDATA")||!ensuredir("E:\\UDATA\\" TMNX_DIAG_SLOT))return -1;
    have_save=nxMountDrive('U',"\\Device\\Harddisk0\\Partition1\\UDATA\\" TMNX_DIAG_SLOT);
    return have_save?0:-1;
}
static int xname(const char *s,char*out,size_t max,int write) {
    const char*pre="";
    if(!s||!out||max<5)return -1;
    if(strncmp(s,"sdmc:/3ds/TMN3DS/",17)==0){s+=17;pre="U:\\";}
    size_t n=strlen(s),a=strlen(pre); if(!n||a+n>=max)return -1;
    memcpy(out,pre,a);for(size_t i=0;i<=n;i++)out[a+i]=s[i]=='/'?'\\':s[i];
    if((out[0]!='D'&&out[0]!='U')||out[1]!=':'||out[2]!='\\')return -1;
    for(const char*p=out+2;*p;p++)if(*p==':'||(*p=='\\'&&p[1]=='.'&&p[2]=='.'&&(!p[3]||p[3]=='\\')))return -1;
    if(write&&out[0]!='U')return -1;if(out[0]=='U'&&!have_save)return -1;return 0;
}
_Static_assert(sizeof(((struct dirent *)0)->d_name) >= TMNX_ASSET_NAME_MAX + 1u,
               "compat dirent must hold a complete ZIP member name");

/* Remains a native FILE for settings and saves. Never return a ZIP view
 * masquerading as FILE*, or silently fall back to a loose asset file. */
FILE *tmnx_fopen(const char *s, const char *m)
{
    char p[MAX_GPATH];
    if (tmnxAssetsOwnsPath(s) || !m ||
        xname(s, p, sizeof p, m[0] != 'r' || strchr(m, '+') != NULL)) {
        errno = EACCES;
        return NULL;
    }
    return fopen(p, m);
}

int tmnx_remove(const char*s){char p[MAX_GPATH];return xname(s,p,sizeof p,1)?-1:remove(p);}
int tmnx_rename(const char*a,const char*b){char p[MAX_GPATH],q[MAX_GPATH];return xname(a,p,sizeof p,1)||xname(b,q,sizeof q,1)?-1:rename(p,q);}
int stat(const char *s, struct stat *st)
{
    if (!st) return -1;
    if (tmnxAssetsOwnsPath(s)) {
        TmnxAssetInfo info;
        if (tmnxAssetStat(s, &info)) return -1;
        st->st_mode = info.directory ? 0040000 : 0100000;
        st->st_size = info.size;
        return 0;
    }
    char p[MAX_GPATH];
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (xname(s, p, sizeof p, 0) || !GetFileAttributesExA(p, GetFileExInfoStandard, &a))
        return -1;
    st->st_mode = (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 0040000 : 0100000;
    st->st_size = ((uint64_t)a.nFileSizeHigh << 32) | a.nFileSizeLow;
    return 0;
}
int mkdir(const char*s,int mode){(void)mode;char p[MAX_GPATH];return xname(s,p,sizeof p,1)||!ensuredir(p)?-1:0;}

struct tmnx_dir {
    union {
        TmnxAssetDir *asset;
        struct { HANDLE h; WIN32_FIND_DATAA found; bool first; } native;
    };
    struct dirent e;
    bool isAsset;
};

DIR *opendir(const char *s)
{
    if (tmnxAssetsOwnsPath(s)) {
        TmnxAssetDir *a = tmnxAssetDirOpen(s);
        if (!a) return NULL;
        DIR *d = calloc(1, sizeof(*d));
        if (!d) {
            tmnxAssetDirClose(a);
            errno = ENOMEM;
            return NULL;
        }
        d->isAsset = true;
        d->asset = a;
        return d;
    }
    char p[MAX_GPATH];
    if (xname(s, p, sizeof(p) - 2, 0)) return NULL;
    size_t l = strlen(p);
    if (p[l - 1] != '\\') p[l++] = '\\';
    p[l++] = '*';
    p[l] = 0;
    DIR *d = calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->native.h = FindFirstFileA(p, &d->native.found);
    if (d->native.h == INVALID_HANDLE_VALUE) {
        free(d);
        return NULL;
    }
    d->native.first = true;
    return d;
}

struct dirent *readdir(DIR *d)
{
    if (!d) return NULL;
    if (d->isAsset) {
        TmnxAssetDirEntry e;
        if (tmnxAssetDirNext(d->asset, &e) != 1) return NULL;
        d->e.d_type = e.directory ? DT_DIR : DT_REG;
        /* Compat dirent names can hold all 255 ZIP path characters + NUL. */
        memcpy(d->e.d_name, e.name, strlen(e.name) + 1);
        return &d->e;
    }
    if (!d->native.first && !FindNextFileA(d->native.h, &d->native.found))
        return NULL;
    d->native.first = false;
    d->e.d_type = (d->native.found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? DT_DIR : DT_REG;
    size_t n = strlen(d->native.found.cFileName);
    if (n >= sizeof(d->e.d_name)) n = sizeof(d->e.d_name) - 1;
    memcpy(d->e.d_name, d->native.found.cFileName, n);
    d->e.d_name[n] = 0;
    return &d->e;
}

int closedir(DIR *d)
{
    if (!d) return -1;
    int rv = d->isAsset ? tmnxAssetDirClose(d->asset) : (FindClose(d->native.h) ? 0 : -1);
    free(d);
    return rv;
}
extern struct mallinfo dlmallinfo(void);
struct mallinfo mallinfo(void){return dlmallinfo();}
void *memalign(size_t align,size_t size){if(!align||(align&(align-1))||size>SIZE_MAX-align+1)return NULL;return aligned_alloc(align,(size+align-1)&~(align-1));}
char *strdup(const char*s){size_t n=strlen(s)+1;char*p=malloc(n);return p?memcpy(p,s,n):NULL;}
int strncasecmp(const char*a,const char*b,size_t n){for(;n--;a++,b++){int aa=tolower((unsigned char)*a),bb=tolower((unsigned char)*b);if(aa!=bb||!aa)return aa-bb;}return 0;}
int strcasecmp(const char*a,const char*b){return strncasecmp(a,b,SIZE_MAX);}
char *strtok_r(char*s,const char*d,char**state){if(!s)s=*state;if(!s)return NULL;s+=strspn(s,d);if(!*s){*state=s;return NULL;}char*t=s+strcspn(s,d);if(*t)*t++=0;*state=t;return s;}
/* NXDK's stock floating text conversions are unimplemented, including strtod. */
#include "decimal.h"
double atof(const char *s){return tmnx_strtod(s,NULL);}
