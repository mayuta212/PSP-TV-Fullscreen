/* PSPTVFullscreen RC1: 04g Auto, GAME-only. 03g never enters the native worker.
 * Progressive: 16:9 -> preset 5 (698x480); 4:3 -> preset 1 (698x360).
 * Interlaced: 16:9 -> preset 5 (698x480); 4:3 -> preset 1 (698x360).
 * Progressive NTSC 0x2D2/LCDC mode1 retains the confirmed rc1 path.
 * For 480i, select the native full-width preset in XMB 0xD1, BEFORE the
 * normal Sony GAME transition to 0x6D1. Never force a 480i LCDC refresh.
 * The previously observed split was traced to the GBS MA/BOB state.
 * Restores Sony native full-width geometry; GBS input must run in BOB mode.
 * Other TV modes are READ-ONLY; unknown layouts are never modified.
 * Diagnostic CSV: ms0:/PSPTVFullscreen_LOG_native.csv
 */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspreg.h>

extern int sceLcdc_driver_451FE1A1(int preset);
extern int sceLcdc_driver_E9DBD35F(int lcdc_mode, int width, int height, int hw_format);

#define LCDC_BASE 0xBE140000u
#define POLL_US 100000u
#define STABLE_US 450000u
#define REFRESH_DELAY_US 400000u
#define STARTUP_TIMEOUT_US 12000000u
#define AFTER_REFRESH_US 1800000u
#define PROBE_PATH "ms0:/PSPTVFullscreen_LOG_native.csv"
#define UNAVAILABLE 0xFFFFFFFFu
#define ROWS_MAX 96u

/* 480i: the only write is the native preset selector, while the system
 * still reports XMB 0xD1/720x503. Allow Sony to configure LCDC normally
 * during its subsequent 0x6D1/720x479 GAME transition.
 * The rc4 direct mode17 write is deliberately DISABLED for 480i. */
enum DisplayKind {
    OTHER=0, LCD=1, AV_P_BASE=2, AV_P_SCALED=3,
    AV_I_BASE=4, AV_I_SCALED=5
};
enum EventKind { SAMPLE=0, SELECTED=1, REFRESHED=2, FINISHED=3, FAILED=4 };
enum LcdcBank { BANK_UNKNOWN=0, BANK_LEGACY=1, BANK_MODERN=2 };

typedef struct {
    unsigned int ms, event, kind, mode, width, height;
    unsigned int syncdiff, xres, yres, shiftx, shifty, realx, realy;
    unsigned int enabled, inputx, inputy, aspect, preset;
    unsigned int select_return, refresh_return, hw_format;
    unsigned int lcdc_flags, coef_h_half, coef_v_half, coef_h_step, coef_v_step;
    unsigned int bank, old_ctrl, new_ctrl, old_xres, old_yres, new_xres, new_yres;
    unsigned int old_syncdiff, old_realx, old_realy, old_shiftx, old_shifty;
} DiagRow;
static DiagRow g_rows[ROWS_MAX];
static unsigned int g_row_count=0, g_diagnostics;

static int g_aspect=-1,g_preset=0,g_select_return=-1,g_refresh_return=-1,g_hw_format=-1;
static int g_refreshed=0;
static int g_early_interlace=0;
static enum LcdcBank g_bank=BANK_UNKNOWN;

static unsigned int reg32(unsigned int off) {
    return *(volatile const unsigned int *)(unsigned long)(LCDC_BASE+off);
}

/* Only 04g Auto may enter. Require the active modern controller. */
static enum LcdcBank detect_bank(void) {
    return reg32(0)==0 && reg32(0x100)==3 ? BANK_MODERN:BANK_UNKNOWN;
}
static unsigned int basic_reg(unsigned int off) {
    if(g_bank==BANK_LEGACY) return reg32(off);
    if(g_bank==BANK_MODERN) return reg32(off+0x100u);
    return UNAVAILABLE;
}
static unsigned int extended_reg(unsigned int off) {
    return g_bank==BANK_MODERN ? reg32(off) : UNAVAILABLE;
}

static int read_tv_type(void) {
    static const char root[]="/system";
    struct RegParam p={0};
    REGHANDLE reg=0,cat=0;
    unsigned int aspect=0xFFFFFFFFu, i;
    int ret;
    p.regtype=1;
    p.namelen=sizeof(root)-1u;
    p.unk2=1; p.unk3=1;
    for(i=0;i<sizeof(root);i++) p.name[i]=root[i];
    ret=sceRegOpenRegistry(&p,1,&reg);
    if(ret<0) return -1;
    ret=sceRegOpenCategory(reg,"/CONFIG/DISPLAY",1,&cat);
    if(ret<0){sceRegCloseRegistry(reg);return -1;}
    ret=sceRegGetKeyValueByName(cat,"aspect_ratio",&aspect,4u);
    sceRegCloseCategory(cat);
    sceRegCloseRegistry(reg);
    if(ret<0 || aspect>1u) return -1;
    return (int)aspect;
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

    /* Confirmed PSP-3000 NTSC progressive baseline. */
    if(mode==0x2D2 && yres==480u) {
        if(enabled==0u && realx==480u && realy==272u &&
           basic_reg(0x44u)==120u && basic_reg(0x40u)==104u)
            return AV_P_BASE;
        if(enabled==1u && realx==698u &&
           (realy==360u || realy==480u) && inx==480u && iny==272u)
            return AV_P_SCALED;
    }

    /* PSP-3000 04g FW6.61 ARK-5 measured 480i GAME state:
     * mode=0x6D1, output 720x479, shiftX=120, shiftY=103,
     * source=480x272, scaler disabled. The earlier 503-508 guard
     * incorrectly described the XMB transition, not the game mode. */
    if(mode==0x6D1 && (yres==479u || yres==480u)) {
        if(yres==479u && enabled==0u && realx==480u && realy==272u &&
           basic_reg(0x44u)==120u && basic_reg(0x40u)==103u)
            return AV_I_BASE;
        if(enabled==1u && realx==698u &&
           (realy==360u || realy==480u) && inx==480u && iny==272u)
            return AV_I_SCALED;
    }
    return OTHER;
}

static int current_hw_format(void) {
    void *fb=0;
    int stride=0,format=-1;
    if(sceDisplayGetFrameBuf(&fb,&stride,&format,0)<0 || fb==0 ||
       stride<480 || (stride&63)!=0 || format<0 || format>3)
        return -1;
    return (int)((0x39u>>((unsigned int)format*2u))&3u);
}

static void record(unsigned int ms,int event,int kind,int mode,int w,int h) {
    DiagRow *r;
    if(!g_diagnostics||g_row_count>=ROWS_MAX) return;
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
static void write_csv(void) {
    static const char header[]="ms,event,kind,mode,w,h,syncdiff,xres,yres,shiftx,shifty,realx,realy,enabled,inx,iny,aspect,preset,select_return,refresh_return,hw_format,lcdc_flags,coef_h_half,coef_v_half,coef_h_step,coef_v_step,bank,old_ctrl,new_ctrl,old_xres,old_yres,new_xres,new_yres,old_syncdiff,old_realx,old_realy,old_shiftx,old_shifty\n";
    SceUID fd=sceIoOpen(PROBE_PATH,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
    unsigned int i;
    if(fd<0) return;
    sceIoWrite(fd,header,sizeof(header)-1u);
    for(i=0;i<g_row_count;i++) {
        const DiagRow *r=&g_rows[i];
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
        p=num(p,r->old_shifty);*p++='\n';
#undef D
#undef X
        sceIoWrite(fd,line,(SceSize)(p-line));
    }
    sceIoClose(fd);
}

int native_run(volatile int *active,unsigned start,unsigned first,unsigned diagnostics) {
    g_diagnostics=diagnostics;
    unsigned int stable_at=start,selected_at=0,refreshed_at=0,last_log=0;
    unsigned int interlace_seen_at=0;
    int last_kind=-1,last_mode=-1,selected=0;
    enum LcdcBank last_bank=BANK_UNKNOWN, selected_bank=BANK_UNKNOWN;
    int kind=OTHER,mode=-1,w=0,h=0;
    if(first!=0xd1 && first!=0xd2 && first!=0x2d2)return 0;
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
        if(!selected && g_bank!=BANK_UNKNOWN && mode==0xD1 && w==720 && h==503 && basic_reg(0x1c)==720 && basic_reg(0x2c)==503 && elapsed<=600000u) {
            g_early_interlace=1;
            g_aspect=read_tv_type();
            selected=1;
            selected_bank=g_bank;
            if(g_aspect<0) {
                record(elapsed/1000u,FAILED,kind,mode,w,h);
                break;
            }
            int cm,cw,ch;
            if(!*active || (int)get_kind(&cm,&cw,&ch)!=kind || cm!=mode || cw!=w || ch!=h ||
               g_bank!=BANK_MODERN || (mode==0xd1 && (sceKernelGetSystemTimeLow()-start>600000u ||
               basic_reg(0x1c)!=720 || basic_reg(0x2c)!=503)))break;
            g_preset=(g_aspect==0)?5:1;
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
            g_aspect=read_tv_type();
            selected=1;
            selected_bank=g_bank;
            if(g_aspect<0) {
                record(elapsed/1000u,FAILED,kind,mode,w,h);
                break;
            }
            int cm,cw,ch;
            if(!*active || (int)get_kind(&cm,&cw,&ch)!=kind || cm!=mode || cw!=w || ch!=h ||
               g_bank!=BANK_MODERN || (mode==0xd1 && (sceKernelGetSystemTimeLow()-start>600000u ||
               basic_reg(0x1c)!=720 || basic_reg(0x2c)!=503)))break;
            g_preset=(g_aspect==0)?5:1;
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
                if(*active && g_hw_format>=0 && get_kind(&cm,&cw,&ch)==AV_P_BASE && g_bank==BANK_MODERN) {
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
    record((unsigned int)(sceKernelGetSystemTimeLow()-start)/1000u,FINISHED,kind,mode,w,h);
    if(g_diagnostics)write_csv();
    return 0;
}
