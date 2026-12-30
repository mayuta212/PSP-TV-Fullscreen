#define PSP_O_WRONLY 1
#define PSP_O_CREAT 2
#define PSP_O_TRUNC 4
int sceIoOpen(const char*,int,int);int sceIoWrite(int,const void*,unsigned);int sceIoClose(int);int sceIoMkdir(const char*,int);
#define PSP_O_APPEND 8

#define PSP_O_RDONLY 16
int sceIoRead(int,void*,unsigned);
#define PSP_O_EXCL 32
