#ifndef PSPTV_FIX27_BOOT_IO_H
#define PSPTV_FIX27_BOOT_IO_H

#include <stdint.h>
#include <string.h>
#include <pspiofilemgr.h>

/* Logical route, not necessarily physical storage (CFW may redirect paths).
 * Separate leaf names prevent truncation collisions if the routes alias. */
#ifndef PTV_BOOT_MS
#define PTV_BOOT_MS "ms0:/PSPTVFullscreen_FIX27_BOOT_MS.txt"
#endif
#ifndef PTV_BOOT_EF
#define PTV_BOOT_EF "ef0:/PSPTVFullscreen_FIX27_BOOT_EF.txt"
#endif

typedef struct {
    unsigned attempts, opened;
    int open_rc, write_rc, close_rc;
} PtvBootRoute;
typedef struct {
    uint32_t session, sequence;
    PtvBootRoute route[2]; /* ms0, ef0 */
} PtvBoot;

static void ptv_boot_hex(char *p, uint32_t v) {
    static const char digits[]="0123456789ABCDEF";
    unsigned i;
    for(i=0;i<8;i++) p[i]=digits[(v>>(28u-4u*i))&15u];
}

static int ptv_boot_write_all(int fd, const char *p, unsigned n) {
    while(n) {
        int rc=sceIoWrite(fd,p,n);
        if(rc<0)return rc;
        if(!rc||(unsigned)rc>n)return -1;
        p+=rc;n-=(unsigned)rc;
    }
    return 0;
}

static void ptv_boot_init(PtvBoot *b,uint32_t session) {
    memset(b,0,sizeof(*b));
    b->session=session;
}

/* Results in a record describe the preceding attempt, so a successful
 * route also retains the other route's failure code. Each call tries both
 * routes even when the first succeeds. No retry loop around a system call. */
static unsigned ptv_boot_emit(PtvBoot *b,const char *stage,uint32_t tick,
                             uint32_t a,uint32_t c,uint32_t d) {
    static const char *const paths[2]={PTV_BOOT_MS,PTV_BOOT_EF};
    char line[256];
    unsigned i,j,len=(unsigned)strlen(stage),success=0,n;
    uint32_t v[16];
    if(len>31)return 0;
    v[0]=b->session;v[1]=++b->sequence;v[2]=tick;
    v[3]=a;v[4]=c;v[5]=d;
    for(i=0;i<2;i++){
        unsigned k=6+5*i;
        v[k]=b->route[i].attempts;
        v[k+1]=b->route[i].opened;
        v[k+2]=(uint32_t)b->route[i].open_rc;
        v[k+3]=(uint32_t)b->route[i].write_rc;
        v[k+4]=(uint32_t)b->route[i].close_rc;
    }
    for(i=0;i<2;i++){
        PtvBootRoute *r=&b->route[i];
        int fd;
        /* Leading LF delimits a possible interrupted record. */
        line[0]='\n';line[1]=i?'E':'M';line[2]=' ';memcpy(line+3,stage,len);
        n=3+len;
        for(j=0;j<16;j++){line[n++]=' ';ptv_boot_hex(line+n,v[j]);n+=8;}
        line[n++]='\n';
        r->attempts++;
        fd=sceIoOpen(paths[i],PSP_O_WRONLY|PSP_O_CREAT|
                     (r->opened?PSP_O_APPEND:PSP_O_TRUNC),0666);
        r->open_rc=fd<0?fd:0;r->write_rc=r->close_rc=0;
        if(fd<0)continue;
        /* Once opened, do not destroy any evidence by truncating again. */
        r->opened=1;
        r->write_rc=ptv_boot_write_all(fd,line,n);
        r->close_rc=sceIoClose(fd);
        if(r->write_rc==0&&r->close_rc>=0)success|=1u<<i;
    }
    return success;
}
#endif
