#ifndef PSPTV_TV_ASPECT_H
#define PSPTV_TV_ASPECT_H
#include <pspreg.h>
/* Read-only Sony TV aspect setting. Never guess on failure. */
static inline int ptv_read_tv_aspect(void){
 static const char root[]="/system";
 struct RegParam p={0};
 REGHANDLE reg=0,cat=0;
 unsigned int aspect=0xFFFFFFFFu,i;
 int ret;
 p.regtype=1;p.namelen=sizeof(root)-1u;p.unk2=1;p.unk3=1;
 for(i=0;i<sizeof(root);i++)p.name[i]=root[i];
 ret=sceRegOpenRegistry(&p,1,&reg);if(ret<0)return -1;
 ret=sceRegOpenCategory(reg,"/CONFIG/DISPLAY",1,&cat);
 if(ret<0){sceRegCloseRegistry(reg);return -1;}
 ret=sceRegGetKeyValueByName(cat,"aspect_ratio",&aspect,4u);
 sceRegCloseCategory(cat);sceRegCloseRegistry(reg);
 return ret<0||aspect>1u?-1:(int)aspect;
}
#endif
