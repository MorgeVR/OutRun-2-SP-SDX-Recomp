/* Portable wheel test build. The launcher owns the calibration.
 * Bind a verified SDL device, never just the first joystick or controller.
 * Positions are the driver's raw readings so inverted and shared pedals work. */
#ifndef OR2_WHEEL_INPUT
#define OR2_WHEEL_INPUT
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
enum { WT_AXES=16, WT_KEYS=9 };
typedef struct {
 int steer,mid,left,right,gas,idle,full,brake,free,down;
 int seat,gain,keys[WT_KEYS];
 int lever[2]; /* One-based TH8A button numbers. Both zero means disabled. */
} WTProfile;
static WTProfile wt;
static char wtGuid[33];
static int wtActive;
static int wtModel(int ix){
 if(ix<0||ix>=SDL_NumJoysticks())return 0;
 int vid=SDL_JoystickGetDeviceVendor(ix),pid=SDL_JoystickGetDeviceProduct(ix);
 /* Only the enumerated T300 modes. The generic boot PID is shared
    with other bases and cannot safely identify a calibrated T300. */
 if(vid==0x044f&&(pid==0xb66e||pid==0xb66f||pid==0xb66d))return 300;
 if(vid==0x046d){
  if(pid==0xc24f||pid==0xc260)return 29;
  if(pid==0xc261||pid==0xc262)return 920;
  if(pid==0xc266||pid==0xc267||pid==0xc26d||pid==0xc26e)return 923;
 }
 const char *s=SDL_JoystickNameForIndex(ix);
 if(!s||(vid!=0x046d&&!strstr(s,"Logitech")))return 0;
 return strstr(s,"G923")?923:strstr(s,"G920")?920:strstr(s,"G29")?29:0;
}
/* The USB TH8A may appear as "T500 RS Gear Shift". Never give it
   a player slot, controller mapping or haptic output. */
static int wtShifter(int i){
 return i>=0&&i<SDL_NumJoysticks()&&SDL_JoystickGetDeviceVendor(i)==0x044f&&
        SDL_JoystickGetDeviceProduct(i)==0xb660;
}
static SDL_Joystick *wtOpenLever(void){
 for(int i=0;i<SDL_NumJoysticks();i++)if(wtShifter(i))return SDL_JoystickOpen(i);
 return NULL;
}
static void wtDeviceGuid(int i,char *g){
 SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i),g,33);
}
static int wtAxisOK(int v){return v>=-32768&&v<=32767;}
static int wtValid(const WTProfile *p,int n){
 if((unsigned)p->seat>1||(p->gain!=0&&p->gain!=5&&p->gain!=10&&p->gain!=20))return 0;
 if((p->lever[0]||p->lever[1])&&(((unsigned)p->lever[0]-1)>=128||
    ((unsigned)p->lever[1]-1)>=128||p->lever[0]==p->lever[1]))return 0;
 if(p->steer<0||p->gas<0||p->brake<0||p->steer>=n||p->gas>=n||p->brake>=n||
    p->steer==p->gas||p->steer==p->brake)return 0;
 if(!wtAxisOK(p->mid)||!wtAxisOK(p->left)||!wtAxisOK(p->right)||!wtAxisOK(p->idle)||
    !wtAxisOK(p->full)||!wtAxisOK(p->free)||!wtAxisOK(p->down))return 0;
 if(abs(p->left-p->mid)<3000||abs(p->right-p->mid)<3000||((p->left<p->mid)==(p->right<p->mid)))return 0;
 if(abs(p->full-p->idle)<4000||abs(p->down-p->free)<4000)return 0;
 if(p->gas==p->brake&&((p->full<p->idle)==(p->down<p->free)))return 0;
 for(int k=0;k<WT_KEYS;k++){
   if(p->keys[k]<-1||p->keys[k]>127)return 0;
   for(int a=0;a<k;a++)if(p->keys[k]>=0&&p->keys[k]==p->keys[a])return 0;
 }
 return 1;
}
static int wtPath(char *path,const char *g){
 if(!g||strlen(g)!=32||strspn(g,"0123456789abcdefABCDEF")!=32)return 0;
#ifdef SDX_PORTABLE_PATH
 int m=snprintf(path,MAX_PATH,"%ls\\Wheel-%s.ini",localRoot.path,g);
#else
 char root[MAX_PATH]={0};
 DWORD n=GetModuleFileNameA(NULL,root,sizeof root);if(!n||n>=sizeof root)return 0;
 char *b=strrchr(root,'\\');if(!b)return 0;*b=0;
 int m=snprintf(path,MAX_PATH,"%s\\..\\Wheel-%s.ini",root,g);
#endif
 return m>0&&m<MAX_PATH-24;
}
enum { WT_SLOTS=3 };
typedef struct { int selected,mask;WTProfile slot[WT_SLOTS]; } WTBank;
static int wtReadSlot(FILE *f,WTProfile *t,int hasLever){
 if(fscanf(f,"%d %d %d %d %d %d %d %d %d %d %d %d",
    &t->steer,&t->mid,&t->left,&t->right,&t->gas,&t->idle,&t->full,&t->brake,&t->free,&t->down,&t->seat,&t->gain)!=12)return 0;
 for(int k=0;k<WT_KEYS;k++)if(fscanf(f,"%d",&t->keys[k])!=1)return 0;
 if(hasLever&&fscanf(f,"%d %d",&t->lever[0],&t->lever[1])!=2)return 0;
 return wtValid(t,WT_AXES);
}
/* Import the original calibration as slot 1. Never silently activate a
   different profile (and potentially its forces) if a file is incomplete. */
static int wtReadBank(const char *g,WTBank *bank){
 char path[MAX_PATH],format[32]={0};
 *bank=(WTBank){0};
 if(!wtPath(path,g))return 0;
 FILE *f=fopen(path,"r");if(!f)return 0;
 WTBank b={0};int ok=fscanf(f,"%31s",format)==1;
 int legacy=!strcmp(format,"SDX-Logitech-1");
 if(legacy||!strcmp(format,"SDX-Wheel-2"))b.mask=1;
 else ok=ok&&!strcmp(format,"SDX-Wheel-3")&&fscanf(f,"%d %d",&b.selected,&b.mask)==2&&
    (unsigned)b.selected<WT_SLOTS&&(unsigned)b.mask<(1u<<WT_SLOTS)&&(b.mask&(1<<b.selected));
 for(int i=0;ok&&i<WT_SLOTS;i++)if(b.mask&(1<<i))ok=wtReadSlot(f,&b.slot[i],!legacy);
 fclose(f);
 if(!ok)return 0;
 *bank=b;return 1;
}
static int wtLoad(const char *g,WTProfile *p){
 WTBank b;if(!wtReadBank(g,&b))return 0;
 *p=b.slot[b.selected];return 1;
}
/* Commit only the visible draft. The three slots and active slot move
   together, so cancelling a change or losing a write leaves the old file. */
static int wtSaveAt(const char *g,const WTProfile *p,int selected){
 char path[MAX_PATH],tmp[MAX_PATH];
 if((unsigned)selected>=WT_SLOTS||!wtValid(p,WT_AXES)||!wtPath(path,g))return 0;
 WTBank b;
 if(!wtReadBank(g,&b)&&GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES)return 0;
 b.selected=selected;b.mask|=1<<selected;b.slot[selected]=*p;
 snprintf(tmp,sizeof tmp,"%s.%lu.tmp",path,GetCurrentProcessId());
 FILE *f=fopen(tmp,"w");if(!f)return 0;
 fprintf(f,"SDX-Wheel-3 %d %d\n",b.selected,b.mask);
 for(int i=0;i<WT_SLOTS;i++)if(b.mask&(1<<i)){
   const WTProfile *v=&b.slot[i];
   fprintf(f,"%d %d %d %d\n%d %d %d %d %d %d\n%d %d\n",v->steer,v->mid,v->left,v->right,
     v->gas,v->idle,v->full,v->brake,v->free,v->down,v->seat,v->gain);
   for(int k=0;k<WT_KEYS;k++)fprintf(f,"%d%c",v->keys[k],k==WT_KEYS-1?'\n':' ');
   fprintf(f,"%d %d\n",v->lever[0],v->lever[1]);
 }
 int ok=!ferror(f);if(fclose(f))ok=0;
 if(ok&&MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 1;
 DeleteFileA(tmp);return 0;
}
static int wtScale(int raw,int start,int end,int dead){
 if(start==end)return 0;
 double v=(raw-start)*100.0/(end-start);
 if(v<=dead)return 0;
 if(v>=100)return 32767;
 return (int)((v-dead)*32767.0/(100-dead)+.5);
}
static int wtSteer(const WTProfile *p,int raw){
 return wtScale(raw,p->mid,p->right,2)-wtScale(raw,p->mid,p->left,2);
}
static int wtPedal(const WTProfile *p,int which,int raw){
 return which?wtScale(raw,p->free,p->down,4):wtScale(raw,p->idle,p->full,4);
}
static int wtInstall(const char *g,const WTProfile *p){
 /* GameController events supply the buttons. The calibrated analog path
    reads raw axes, including axes that SDL would otherwise treat as sticks. */
 const char *buttons[]={"start","a","b","y","dpup","dpdown","back","leftshoulder","rightshoulder"};
 char map[640];
 int n=snprintf(map,sizeof map,"%s,SDX calibrated wheel,leftx:a%d%s,righttrigger:a%d%s,lefttrigger:a%d%s,dpleft:h0.8,dpright:h0.2,",
     g,p->steer,p->left>p->right?"~":"",p->gas,p->full<p->idle?"~":"",p->brake,p->down<p->free?"~":"");
 for(int k=0;k<WT_KEYS;k++)if(p->keys[k]>=0)
    n+=snprintf(map+n,sizeof map-n,"%s:b%d,",buttons[k],p->keys[k]);
 if(p->keys[4]<0)strcat(map,"dpup:h0.1,");
 if(p->keys[5]<0)strcat(map,"dpdown:h0.4,");
 if(SDL_GameControllerAddMapping(map)<0)return 0;
 wt=*p;memcpy(wtGuid,g,33);wtActive=1;return 1;
}
static int wtIndex(int ix){
 if(!wtActive||!wtModel(ix))return 0;
 char g[33];wtDeviceGuid(ix,g);return !strcmp(g,wtGuid);
}
static int wtPad(SDL_GameController *p){
 if(!wtActive||!p)return 0;
 SDL_Joystick *js=SDL_GameControllerGetJoystick(p);if(!js)return 0;
 char g[33];SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(js),g,33);return !strcmp(g,wtGuid);
}
static int wtSteering(SDL_GameController *p){
 return wtSteer(&wt,SDL_JoystickGetAxis(SDL_GameControllerGetJoystick(p),wt.steer));
}
static int wtTrigger(SDL_GameController *p,int brake){
 /* A newly opened device may report zero until its first pedal sample.
    Never launch a car on an uninitialised half-pressed accelerator. */
 static SDL_JoystickID prior=-1;static int armed[2];
 SDL_Joystick *js=SDL_GameControllerGetJoystick(p);
 SDL_JoystickID id=SDL_JoystickInstanceID(js);
 if(id!=prior){prior=id;armed[0]=armed[1]=0;}
 int value=wtPedal(&wt,brake,SDL_JoystickGetAxis(js,brake?wt.brake:wt.gas));
 if(!value)armed[brake]=1;
 return armed[brake]?value:0;
}
/* Suppress held input on attach, unpause and driver handover.
   The lever works alongside the paddles, exclusively in a race. */
static int wtLeverStep(SDL_Joystick *js,const WTProfile *p,int active,int *armed){
 if(!js||!active||!p->lever[0]||!SDL_JoystickGetAttached(js)||
    SDL_JoystickNumButtons(js)<p->lever[0]||SDL_JoystickNumButtons(js)<p->lever[1]){
  *armed=0;return 0;
 }
 int up=SDL_JoystickGetButton(js,p->lever[0]-1),down=SDL_JoystickGetButton(js,p->lever[1]-1);
 if(!up&&!down){*armed=1;return 0;}
 int step=*armed?up-down:0;
 *armed=0;return step;
}
static void wtFromLauncher(void){
 char g[40]={0};WTProfile p;
 if(GetEnvironmentVariableA("OR2_WHEEL_GUID",g,sizeof g)!=32||!wtLoad(g,&p))return;
 if(wtInstall(g,&p))fprintf(stderr,"[wheel] profile loaded, preferred split seat %d, output limit %d%%\n",p.seat+1,p.gain);
}
#endif
