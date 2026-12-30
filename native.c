/* EXP21_FIX13: 04g Auto, GAME-only. 03g never enters the native worker.
 * Progressive: 16:9 -> preset 5 (698x480); 4:3 -> preset 1 (698x360).
 * Interlaced: 16:9 -> preset 5 (698x480); 4:3 -> preset 1 (698x360).
 * Progressive NTSC 0x2D2/LCDC mode1 retains the confirmed rc1 path.
 * For 480i, select the native full-width preset in XMB 0xD1, BEFORE the
 * normal Sony GAME transition to 0x6D1. Never force a 480i LCDC refresh.
 * The previously observed split was traced to the GBS MA/BOB state.
 * Restores Sony native full-width geometry; GBS input must run in BOB mode.
 * Other TV modes are READ-ONLY; unknown layouts are never modified.
 * Diagnostic CSV: ms0:/PSPTVFullscreen_EXP21_FIX13/native_XXXXXXXX/trace.csv
 */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include "tv_aspect.h"

extern int sceLcdc_driver_451FE1A1(int preset);
extern int sceLcdc_driver_E9DBD35F(int lcdc_mode, int width, int height, int hw_format);

#define LCDC_BASE 0xBE140000u
#define POLL_US 100000u
#define STABLE_US PTV_NATIVE_STABLE_US
#define REFRESH_DELAY_US 400000u
#define STARTUP_TIMEOUT_US PTV_NATIVE_STARTUP_US
#define AFTER_REFRESH_US 1800000u
#include "storage.h"
#include "native_policy.h"
#define NATIVE_ROOT ROOT_MS
#define UNAVAILABLE 0xFFFFFFFFu
#define ROWS_MAX (MONITOR_LIMIT_US / MONITOR_US + 128u)
#define MONITOR_US 250000u
#define MONITOR_LIMIT_US 180000000u
#define MONITOR_HEARTBEAT_US 5000000u

/* 480i: the only write is the native preset selector, while the system
 * still reports XMB 0xD1/720x503. Allow Sony to configure LCDC normally
 * during its subsequent 0x6D1/720x479 GAME transition.
 * The rc4 direct mode17 write is deliberately DISABLED for 480i. */
enum DisplayKind {
    OTHER=0, LCD=1, AV_P_BASE=2, AV_P_SCALED=3,
    AV_I_BASE=4, AV_I_SCALED=5
};
enum EventKind { SAMPLE=0, SELECTED=1, REFRESHED=2, FINISHED=3, FAILED=4, MONITOR=5 };
enum LcdcBank { BANK_UNKNOWN=0, BANK_LEGACY=1, BANK_MODERN=2 };

typedef struct {
    unsigned int ms, event, kind, mode, width, height;
    unsigned int syncdiff, xres, yres, shiftx, shifty, realx, realy;
    unsigned int enabled, inputx, inputy, aspect, preset;
    unsigned int select_return, refresh_return, hw_format;
    unsigned int lcdc_flags, coef_h_half, coef_v_half, coef_h_step, coef_v_step;
    unsigned int bank, old_ctrl, new_ctrl, old_xres, old_yres, new_xres, new_yres;
    unsigned int old_syncdiff, old_realx, old_realy, old_shiftx, old_shifty;
    unsigned int fb_addr, fb_stride, fb_format;
} DiagRow;
static DiagRow g_rows[ROWS_MAX];
static unsigned int g_row_count=0;
static SceUID g_csv_fd=-1;
static unsigned int g_csv_written=0;
static void flush_csv(void);

static int g_aspect=-1,g_preset=0,g_select_return=-1,g_refresh_return=-1,g_hw_format=-1;
static int g_refreshed=0;
static int g_early_interlace=0;
static enum LcdcBank g_bank=BANK_UNKNOWN;

static unsigned int reg32(unsigned int off) {
    return *(volatile const unsigned int *)(unsigned long)(LCDC_BASE+off);
}

/* Only 04g Auto may enter. Require the active modern controller. */
static enum LcdcBank detect_bank(void) {
    unsigned legacy=reg32(0);
    if(legacy!=0)return BANK_UNKNOWN;
    return ptv_active_bank(legacy,reg32(0x100))==PTV_BANK_MODERN?BANK_MODERN:BANK_UNKNOWN;
}
static unsigned int basic_reg(unsigned int off) {
    if(g_bank==BANK_LEGACY) return reg32(off);
    if(g_bank==BANK_MODERN) return reg32(off+0x100u);
    return UNAVAILABLE;
}
static unsigned int extended_reg(unsigned int off) {
    return g_bank==BANK_MODERN ? reg32(off) : UNAVAILABLE;
}

/* Outputs diagnostic base state even when classification is OTHER. */
static enum DisplayKind get_kind(int *mode_out,int *w_out,int *h_out) {
    int mode=-1,w=0,h=0;
    unsigned int xres,yres,syncdiff,enabled,realx,realy,inx,iny;
    g_bank=detect_bank();
    if(sceDisplayGetMode(&mode,&w,&h)<0) {
        *mode_out=-1;*w_out=0;*h_out=0;
        return OTHER;
    }
    *mode_out=mode; *w_out=w; *h_out=h;
    if(w!=480 || h!=272 || g_bank==BANK_UNKNOWN) return OTHER;
    xres=basic_reg(0x1Cu);yres=basic_reg(0x2Cu);
    if(mode==0 && xres==480u && yres==272u) return LCD;
    syncdiff=basic_reg(0x04u);
    if(syncdiff!=1u || xres!=720u) return OTHER;
    enabled=extended_reg(0x180u);
    realx=basic_reg(0x48u);realy=basic_reg(0x4Cu);
    inx=extended_reg(0x184u);iny=extended_reg(0x188u);

    PtvGeometry g={(uint32_t)mode,(uint32_t)w,(uint32_t)h,syncdiff,xres,yres,
                   basic_reg(0x44u),basic_reg(0x40u),realx,realy,enabled,inx,iny};
    switch(ptv_modern_geometry(&g)){
    case PTV_GEOM_P_BASE:return AV_P_BASE;
    case PTV_GEOM_P_SCALED:return AV_P_SCALED;
    case PTV_GEOM_I_BASE:return AV_I_BASE;
    case PTV_GEOM_I_SCALED:return AV_I_SCALED;
    default:return OTHER;
    }
}

static int current_hw_format(void) {
    void *fb=0;
    int stride=0,format=-1;
    if(sceDisplayGetFrameBuf(&fb,&stride,&format,0)<0 || fb==0 ||
       stride<480 || (stride&63)!=0 || format<0 || format>3)
        return -1;
    return ptv_native_hw_format((uint32_t)format);
}

static void record(unsigned int ms,int event,int kind,int mode,int w,int h) {
    DiagRow *r;
    if(g_row_count>=ROWS_MAX) return;
    r=&g_rows[g_row_count++];
    r->ms=ms; r->event=(unsigned int)event; r->kind=(unsigned int)kind;
    r->mode=(unsigned int)mode;r->width=(unsigned int)w;r->height=(unsigned int)h;
    r->syncdiff=basic_reg(0x04u);
    r->xres=basic_reg(0x1Cu);r->yres=basic_reg(0x2Cu);
    r->shiftx=basic_reg(0x44u);r->shifty=basic_reg(0x40u);
    r->realx=basic_reg(0x48u);r->realy=basic_reg(0x4Cu);
    r->enabled=extended_reg(0x180u);r->inputx=extended_reg(0x184u);r->inputy=extended_reg(0x188u);
    r->aspect=(unsigned int)g_aspect;r->preset=(unsigned int)g_preset;
    r->select_return=(unsigned int)g_select_return;
    r->refresh_return=(unsigned int)g_refresh_return;
    r->hw_format=(unsigned int)g_hw_format;
    r->lcdc_flags=extended_reg(0x1A0u);
    r->coef_h_half=extended_reg(0x18Cu);
    r->coef_v_half=extended_reg(0x190u);
    r->coef_h_step=extended_reg(0x194u);
    r->coef_v_step=extended_reg(0x198u);
    r->bank=(unsigned int)g_bank;
    r->old_ctrl=reg32(0x000u);r->new_ctrl=reg32(0x100u);
    r->old_xres=reg32(0x01Cu);r->old_yres=reg32(0x02Cu);
    r->new_xres=reg32(0x11Cu);r->new_yres=reg32(0x12Cu);
    r->old_syncdiff=reg32(0x004u);r->old_realx=reg32(0x048u);r->old_realy=reg32(0x04Cu);
    r->old_shiftx=reg32(0x044u);r->old_shifty=reg32(0x040u);
    { void *fb=0; int stride=0,format=-1;
      int ret=sceDisplayGetFrameBuf(&fb,&stride,&format,0);
      r->fb_addr=ret<0?UNAVAILABLE:(unsigned int)(unsigned long)fb;
      r->fb_stride=ret<0?UNAVAILABLE:(unsigned int)stride;
      r->fb_format=ret<0?UNAVAILABLE:(unsigned int)format;
    }
    flush_csv();
}
static char *num(char *p,unsigned int v) {
    char t[11];int n=0;
    do {t[n++]=(char)('0'+v%10u);v/=10u;}while(v && n<11);
    while(n) *p++=t[--n];
    return p;
}
static char *hex(char *p,unsigned int v) {
    static const char digits[]="0123456789ABCDEF";
    int k;*p++='0';*p++='x';
    for(k=7;k>=0;k--) *p++=digits[(v>>(k*4))&15u];
    return p;
}
static SceUID open_native_csv(unsigned int start) {
    char dir[]=NATIVE_ROOT "/native_00000000";
    char path[sizeof(dir)+10];
    unsigned int i,j;
    static const char digits[]="0123456789ABCDEF";
    sceIoMkdir(NATIVE_ROOT,0777);
    for(i=0;i<32;i++) {
        unsigned int id=start+i;
        for(j=0;j<8;j++)dir[sizeof(dir)-2-j]=digits[(id>>(j*4))&15u];
        if(sceIoMkdir(dir,0777)<0)continue;
        for(j=0;j<sizeof(dir)-1;j++)path[j]=dir[j];
        {static const char suffix[]="/trace.csv";unsigned int k;
         for(k=0;k<sizeof(suffix);k++)path[j+k]=suffix[k];}
        return sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
    }
    return -1;
}
static int csv_write(const char *p,unsigned int n) {
    while(n) {
        int z=sceIoWrite(g_csv_fd,p,n);
        if(z<=0 || (unsigned int)z>n) {sceIoClose(g_csv_fd);g_csv_fd=-1;return -1;}
        p+=z;n-=(unsigned int)z;
    }
    return 0;
}
static void begin_csv(unsigned int start) {
    static const char header[]="ms,event,kind,mode,w,h,syncdiff,xres,yres,shiftx,shifty,realx,realy,enabled,inx,iny,aspect,preset,select_return,refresh_return,hw_format,lcdc_flags,coef_h_half,coef_v_half,coef_h_step,coef_v_step,bank,old_ctrl,new_ctrl,old_xres,old_yres,new_xres,new_yres,old_syncdiff,old_realx,old_realy,old_shiftx,old_shifty,fb_addr,fb_stride,fb_format\n";
    g_csv_written=0;
    g_csv_fd=open_native_csv(start);
    if(g_csv_fd>=0)csv_write(header,sizeof(header)-1u);
}
static void flush_csv(void) {
    while(g_csv_fd>=0 && g_csv_written<g_row_count) {
        const DiagRow *r=&g_rows[g_csv_written];
        char line[512],*p=line;
#define D(v) do{p=num(p,(v));*p++=',';}while(0)
#define X(v) do{p=hex(p,(v));*p++=',';}while(0)
        D(r->ms);D(r->event);D(r->kind);X(r->mode);D(r->width);D(r->height);
        D(r->syncdiff);D(r->xres);D(r->yres);D(r->shiftx);D(r->shifty);
        D(r->realx);D(r->realy);D(r->enabled);D(r->inputx);D(r->inputy);
        X(r->aspect);D(r->preset);X(r->select_return);X(r->refresh_return);
        X(r->hw_format);X(r->lcdc_flags);X(r->coef_h_half);
        X(r->coef_v_half);X(r->coef_h_step);X(r->coef_v_step);
        D(r->bank);X(r->old_ctrl);X(r->new_ctrl);
        D(r->old_xres);D(r->old_yres);D(r->new_xres);D(r->new_yres);
        D(r->old_syncdiff);D(r->old_realx);D(r->old_realy);D(r->old_shiftx);
        D(r->old_shifty);X(r->fb_addr);D(r->fb_stride);
        p=num(p,r->fb_format);*p++='\n';
#undef D
#undef X
        if(csv_write(line,(unsigned int)(p-line))<0)return;
        g_csv_written++;
    }
}

int native_run(volatile int *active,unsigned start,unsigned first) {
    unsigned int stable_at=start,selected_at=0,refreshed_at=0,last_log=0;
    unsigned int interlace_seen_at=0;
    int last_kind=-1,last_mode=-1,selected=0,called=0;
    enum LcdcBank last_bank=BANK_UNKNOWN, selected_bank=BANK_UNKNOWN;
    int kind=OTHER,mode=-1,w=0,h=0;
    if(first!=0xd1 && first!=0xd2 && first!=0x2d2)return PTV_NATIVE_NO_CALL;
    /* A new invocation must not inherit a prior select or refresh. */
    g_row_count=0;g_aspect=-1;g_preset=0;g_select_return=g_refresh_return=g_hw_format=-1;
    g_refreshed=g_early_interlace=0;g_bank=BANK_UNKNOWN;
    begin_csv(start);
    while(*active) {
        unsigned int now=sceKernelGetSystemTimeLow();
        unsigned int elapsed=(unsigned int)(now-start);
        kind=get_kind(&mode,&w,&h);
        if(kind!=last_kind || mode!=last_mode || g_bank!=last_bank) {
            stable_at=now;last_kind=kind;last_mode=mode;last_bank=g_bank;
            record(elapsed/1000u,SAMPLE,kind,mode,w,h);
            last_log=now;
        } else if((unsigned int)(now-last_log)>=1000000u) {
            record(elapsed/1000u,SAMPLE,kind,mode,w,h);
            last_log=now;
        }
        if(elapsed>=STARTUP_TIMEOUT_US || g_bank!=BANK_MODERN)break;
        if(first==0xd1 ? (mode!=0xd1 && mode!=0x6d1) :
           (mode!=0xd2 && mode!=0x2d2))break;

        /* Preselect 480i scaler BEFORE the normal GAME display transition.
         * No manual LCDC SetMode and no writes to display registers.
         * If the module started late, do not enter this path. */
        if(!selected && g_bank!=BANK_UNKNOWN && mode==0xd1 && w==720 && h==503 && ptv_native_early(mode,w,h,basic_reg(0x1c),basic_reg(0x2c),elapsed)) {
            g_early_interlace=1;
            g_aspect=ptv_read_tv_aspect();
            selected=1;
            selected_bank=g_bank;
            if(g_aspect<0) {
                record(elapsed/1000u,FAILED,kind,mode,w,h);
                break;
            }
            int cm,cw,ch;
            if(!*active || (int)get_kind(&cm,&cw,&ch)!=kind || cm!=mode || cw!=w || ch!=h ||
               g_bank!=BANK_MODERN || detect_bank()!=BANK_MODERN ||
               (mode==0xd1 && !ptv_native_early(cm,cw,ch,basic_reg(0x1c),basic_reg(0x2c),
                                                sceKernelGetSystemTimeLow()-start)))break;
            g_preset=ptv_native_preset(g_aspect);
            called=1;
            g_select_return=sceLcdc_driver_451FE1A1(g_preset);
            selected_at=now;
            record(elapsed/1000u,SELECTED,kind,mode,w,h);
            if(g_select_return!=0) break;
        }
        if(!selected && kind==AV_I_BASE && (unsigned int)(now-stable_at)>=STABLE_US) {
            /* Too late to safely preselect; never force LCDC id17. */
            record(elapsed/1000u,FAILED,kind,mode,w,h);
            break;
        }
        if(!selected && kind==AV_P_BASE && (unsigned int)(now-stable_at)>=STABLE_US) {
            g_aspect=ptv_read_tv_aspect();
            selected=1;
            selected_bank=g_bank;
            if(g_aspect<0) {
                record(elapsed/1000u,FAILED,kind,mode,w,h);
                break;
            }
            int cm,cw,ch;
            if(!*active || (int)get_kind(&cm,&cw,&ch)!=kind || cm!=mode || cw!=w || ch!=h ||
               g_bank!=BANK_MODERN || detect_bank()!=BANK_MODERN ||
               (mode==0xd1 && !ptv_native_early(cm,cw,ch,basic_reg(0x1c),basic_reg(0x2c),
                                                sceKernelGetSystemTimeLow()-start)))break;
            g_preset=ptv_native_preset(g_aspect);
            called=1;
            g_select_return=sceLcdc_driver_451FE1A1(g_preset);
            selected_at=now;
            record(elapsed/1000u,SELECTED,kind,mode,w,h);
            if(g_select_return!=0 || kind==LCD) break;
        }
        /* Never reconfigure if the active layout changed after selection.
         * A transient unknown state is harmless; wait for the original bank.
         */
        if(selected && g_bank!=BANK_UNKNOWN && g_bank!=selected_bank) {
            record(elapsed/1000u,FAILED,kind,mode,w,h);
            break;
        }
        if(selected && g_bank==selected_bank) {
            if(g_early_interlace) {
                if(kind==AV_I_BASE || kind==AV_I_SCALED) {
                    if(interlace_seen_at==0) interlace_seen_at=now;
                    if(kind==AV_I_SCALED &&
                       (unsigned int)(now-interlace_seen_at)>=300000u) break;
                    if((unsigned int)(now-interlace_seen_at)>=3000000u) break;
                }
                /* Never run an explicit LCDC mode reconfiguration here. */
            } else {
            if(kind==AV_P_SCALED) break;
            if(!g_refreshed && kind==AV_P_BASE &&
               (unsigned int)(now-selected_at)>=REFRESH_DELAY_US &&
               (unsigned int)(now-stable_at)>=STABLE_US) {
                g_refreshed=1;
                g_hw_format=current_hw_format();
                int cm,cw,ch;
                if(*active && g_hw_format>=0 && get_kind(&cm,&cw,&ch)==AV_P_BASE && g_bank==BANK_MODERN &&
                   current_hw_format()==g_hw_format && detect_bank()==BANK_MODERN && *active) {
                    /* RC7 progressive path; legacy hardware is experimental. */
                    g_refresh_return=sceLcdc_driver_E9DBD35F(1,480,272,g_hw_format);
                }
                refreshed_at=now;
                record(elapsed/1000u,REFRESHED,kind,mode,w,h);
            }
            if(g_refreshed && (unsigned int)(now-refreshed_at)>=AFTER_REFRESH_US)
                break;
            }
        }
        sceKernelDelayThread(POLL_US);
    }
    kind=get_kind(&mode,&w,&h);
    /* Diagnostic only: never call preset/refresh from this loop. */
    if(*active && (kind==AV_P_SCALED || kind==AV_I_SCALED)) {
        unsigned int monitor_start=sceKernelGetSystemTimeLow(), saved=monitor_start;
        int pk=kind,pm=mode,pw=w,ph=h;
        enum LcdcBank pb=g_bank;
        record((monitor_start-start)/1000u,MONITOR,kind,mode,w,h);
        while(*active && g_csv_fd>=0 && g_row_count<ROWS_MAX-1u &&
              (unsigned int)(sceKernelGetSystemTimeLow()-monitor_start)<MONITOR_LIMIT_US) {
            unsigned int now;
            sceKernelDelayThread(MONITOR_US);
            if(!*active)break;
            now=sceKernelGetSystemTimeLow();
            kind=get_kind(&mode,&w,&h);
            if(kind!=pk || mode!=pm || w!=pw || h!=ph || g_bank!=pb ||
               (unsigned int)(now-saved)>=MONITOR_HEARTBEAT_US) {
                record((now-start)/1000u,MONITOR,kind,mode,w,h);
                pk=kind;pm=mode;pw=w;ph=h;pb=g_bank;saved=now;
            }
        }
    }
    record((unsigned int)(sceKernelGetSystemTimeLow()-start)/1000u,FINISHED,kind,mode,w,h);
    flush_csv();
    if(g_csv_fd>=0){sceIoClose(g_csv_fd);g_csv_fd=-1;}
    return (int)ptv_native_result(called,kind==AV_P_SCALED||kind==AV_I_SCALED);
}

