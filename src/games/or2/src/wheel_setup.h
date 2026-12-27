/* Per-device wheel setup, drawn by the existing launcher. A keyboard works
   through the whole workflow even before a controller mapping exists. */
typedef struct {
 WTProfile p;int stage,n,origin[WT_AXES],raw[WT_AXES];
 int button,leverStep,leverFirst,leverConnected,slot,saved;
 const wchar_t *notice;
} WTDraft;
/* A short, local scan report for issue #5. Do not log device names,
   paths, serials, GUIDs, account names or raw control samples. */
static void wtReport(int selected, SDL_Joystick *js){
 wchar_t path[MAX_PATH];
 int n=swprintf(path,MAX_PATH,L"%ls\\Wheel-check.txt",localRoot.path);
 if(n<1||n>=MAX_PATH)return;
 FILE *f=_wfopen(path,L"w");
 if(!f)return;
 SDL_version version;SDL_GetVersion(&version);
 int count=SDL_NumJoysticks();
 fprintf(f,"SDX Wheel Test 03 / SDL %u.%u.%u / devices=%d\n",
   version.major,version.minor,version.patch,count);
 for(int i=0;i<count;i++){
   fprintf(f,"Device %d VID=%04x PID=%04x model=%d gamepad=%d%s\n",i,
    SDL_JoystickGetDeviceVendor(i),SDL_JoystickGetDeviceProduct(i),
    wtModel(i),SDL_IsGameController(i),i==selected?" selected":wtShifter(i)?" TH8A":"");
 }
 if(js)fprintf(f,"Opened: axes=%d buttons=%d hats=%d\n",
   SDL_JoystickNumAxes(js),SDL_JoystickNumButtons(js),SDL_JoystickNumHats(js));
 else fputs(selected<0?"No supported wheel found.\n":"Could not open wheel.\n",f);
 fclose(f);
}
static int wtFind(void){
 for(int i=0;i<SDL_NumJoysticks();i++)if(wtModel(i))return i;
 return -1;
}
static void wtStart(WTDraft *d,int n){
 memset(d,0,sizeof *d);
 d->n=n<WT_AXES?n:WT_AXES;d->button=-1;
 for(int k=0;k<WT_KEYS;k++)d->p.keys[k]=-1;
}
static void wtDrafts(WTDraft drafts[WT_SLOTS],WTDraft *d,const char *g,int n){
 WTBank b;wtReadBank(g,&b);
 for(int i=0;i<WT_SLOTS;i++){
   WTDraft *v=&drafts[i];wtStart(v,n);
   v->slot=i;v->saved=b.mask;
   if((b.mask&(1<<i))&&wtValid(&b.slot[i],v->n)){v->p=b.slot[i];v->stage=5;}
 }
 *d=drafts[b.selected];
}
static void wtSwitch(WTDraft drafts[WT_SLOTS],WTDraft *d,int i){
 if((unsigned)i>=WT_SLOTS||i==d->slot||d->button>=0||d->leverStep)return;
 drafts[d->slot]=*d;
 WTDraft *next=&drafts[i];
 if(!next->stage&&!(next->saved&(1<<i))&&d->stage==5){
   next->p=d->p;next->p.gain=0;next->stage=5;
   next->notice=L"Copied settings. Forces off. Enter saves.";
 }
 memcpy(next->raw,d->raw,sizeof next->raw);
 next->leverConnected=d->leverConnected;
 *d=*next;
}
static int wtLargest(WTDraft *d,int avoid){
 int largest=3999,index=-1;
 for(int i=0;i<d->n;i++)if(i!=avoid){
   int change=abs(d->raw[i]-d->origin[i]);
   if(change>largest){largest=change;index=i;}
 }
 return index;
}
static void wtCapture(WTDraft *d){
 WTProfile *p=&d->p;
 int i=wtLargest(d,d->stage>=3?p->steer:-1);
 d->notice=NULL;
 switch(d->stage){
 case 0:
  memcpy(d->origin,d->raw,sizeof d->raw);break;
 case 1:
  if(i<0){d->notice=L"Turn farther left, hold and press Enter.";return;}
  p->steer=i;p->mid=d->origin[i];p->left=d->raw[i];break;
 case 2:
  p->right=d->raw[p->steer];
  if(abs(p->right-p->mid)<3000||((p->right<p->mid)==(p->left<p->mid))){
   d->notice=L"Turn right past the centre point and hold.";return;
  }break;
 case 3:
  if(i<0){d->notice=L"Hold the accelerator down. Press R to start over.";return;}
  p->gas=i;p->idle=d->origin[i];p->full=d->raw[i];break;
 case 4:
  if(i<0){d->notice=L"Release the gas and press the brake fully.";return;}
  p->brake=i;p->free=d->origin[i];p->down=d->raw[i];
  if(!wtValid(p,d->n)){d->notice=L"Check both pedals. Press R to recalibrate.";return;}
  break;
 default:return;
 }
 d->stage++;
}
static void wtBind(WTDraft *d,int key){
 if(d->button<0||d->button>=WT_KEYS||key>127)return;
 if(key>=0)for(int j=0;j<WT_KEYS;j++)if(d->p.keys[j]==key)d->p.keys[j]=-1;
 d->p.keys[d->button]=key;
 if(++d->button==WT_KEYS)d->button=-1;
 d->notice=NULL;
}
static void wtMeter(HDC dc,int y,const wchar_t *name,int val,int steer){
 wchar_t text[24];
 label(dc,680,y,21,0,WHITE,name);
 swprintf(text,24,L"%d%%",(int)lrintf(val*100.f/32767));
 label(dc,1058,y,21,1,GOLD,text);
 int x=680,w=446,span=val*(steer?w/2:w)/32767;
 pause_fill(dc,x,y+34,w,14,SLATE);
 if(steer)x+=w/2;
 if(span)pause_fill(dc,x+(span<0?span:0),y+34,abs(span),14,steer?ICE:GOLD);
 if(steer)pause_fill(dc,x-1,y+30,2,22,WHITE);
}
static void wtDraw(HDC dc,WTDraft *d,const wchar_t *deviceName){
 const wchar_t *steps[]={L"Centre the wheel",L"Turn left",L"Turn right",L"Press the accelerator",L"Press the brake",L"Check your inputs"};
 const wchar_t *hint[]={L"Cycle each pedal once, then release both.",L"Hold the left limit you want to use.",L"Hold the right limit you want to use.",L"Straighten up and hold full throttle.",L"Release the gas and hold full brake.",L"Try the wheel and both pedals."};
 const wchar_t *keys[]={L"Start / pause",L"Select / View",L"Back  /  B",L"Extra pause",L"Shift up",L"Shift down",L"Insert coin",L"Previous track",L"Next track"};
 wchar_t s[128];sunset_drive(dc);
 label(dc,78,40,19,0,ICE,L"S D X     /     W H E E L     T E S T     0 3");
 label(dc,80,74,55,1,PINK,L"Wheel setup");label(dc,76,69,55,1,WHITE,L"Wheel setup");
 if(!deviceName){
   label(dc,78,189,34,1,GOLD,L"No wheel detected");
   label(dc,78,258,23,0,WHITE,L"Connect a T300RS, G29, G920 or G923.");
   label(dc,78,303,22,0,WHITE,L"Check USB, power and the wheel driver,");
   label(dc,78,337,22,0,WHITE,L"then press Enter to scan again.");
   label(dc,78,394,19,0,ICE,L"Scan report    /    Local\\Wheel-check.txt");
   label(dc,78,677,21,0,ICE,L"Enter   Rescan                  Esc   Back");return;
 }
 fit(dc,78,147,24,513,ICE,deviceName);
 pause_fill(dc,631,29,548,166,NAVY);
 label(dc,646,40,18,0,ICE,L"WHEEL PROFILES     /     PRESS  1   2   3");
 for(int i=0;i<WT_SLOTS;i++){
   int x=647+i*177,active=i==d->slot;
   pause_fill(dc,x,85,162,63,active?GOLD:SLATE);
   swprintf(s,128,L"%d    %ls",i+1,(d->saved&(1<<i))?L"Saved":L"New");
   label(dc,x+17,99,23,1,active?NAVY:WHITE,s);
 }
 label(dc,648,156,17,0,WHITE,L"Enter saves the selected profile only.");
 panel(dc,58,216,558,395,ICE);
 panel(dc,650,216,515,395,GOLD);
 const WTProfile *p=&d->p;int stage=d->stage;
 if(d->leverStep){
   label(dc,86,250,19,0,ICE,L"TH8A    /    USB SEQUENTIAL");
   label(dc,86,285,38,1,GOLD,d->leverStep==1?L"Shift up":L"Shift down");
   label(dc,86,367,21,0,WHITE,L"Move the lever, then return to neutral.");
   label(dc,86,405,20,0,WHITE,L"Use a different position for each shift.");
   label(dc,86,463,20,0,ICE,L"Esc cancels. Delete clears both shifts.");
 }else if(d->button>=0){
   swprintf(s,128,L"BUTTON    /    %02d   OF   %02d",d->button+1,WT_KEYS);
   label(dc,86,250,19,0,ICE,s);
   fit(dc,86,285,40,485,GOLD,keys[d->button]);
   label(dc,86,371,22,0,WHITE,L"Press a button on your wheel.");
   label(dc,86,409,20,0,WHITE,L"Enter skips this action. Esc ends binding.");
 }else{
   swprintf(s,128,L"CALIBRATION    /    %02d   OF   06",stage+1);
   label(dc,86,249,19,0,ICE,s);
   fit(dc,86,284,39,480,GOLD,steps[stage]);
   label(dc,86,349,21,0,WHITE,hint[stage]);
   if(stage==5){
    label(dc,86,390,21,1,GOLD,L"B     Map buttons and paddles");
    if(p->lever[0])swprintf(s,128,L"S     TH8A    /    + %d    - %d    %ls",p->lever[0],p->lever[1],d->leverConnected?L"":L"Offline");
    else wcscpy(s,d->leverConnected?L"S     Map USB shifter (TH8A)":L"S     Scan for USB shifter (TH8A)");
    label(dc,86,422,19,0,ICE,s);
    swprintf(s,128,L"P     Split Screen seat      Player %d",p->seat+1);
    label(dc,86,454,19,0,ICE,s);
    if(p->gain)swprintf(s,128,L"F     Force feedback limit      %d%%",p->gain);
    else wcscpy(s,L"F     Force feedback      Off");
    label(dc,86,486,19,0,p->gain?GOLD:ICE,s);
    label(dc,86,519,17,0,WHITE,L"F8 cuts wheel forces for the current game.");
   }else{
    label(dc,86,412,21,0,ICE,L"Hold the position and press Enter.");
    label(dc,86,473,18,0,WHITE,L"Wheel feedback is off during setup.");
   }
 }
 if(d->notice)fit(dc,86,554,20,489,GOLD,d->notice);
 label(dc,680,249,19,0,ICE,stage==5?L"LIVE INPUTS":L"RAW AXES");
 if(stage==5){
   wtMeter(dc,298,L"Steering",wtSteer(p,d->raw[p->steer]),1);
   wtMeter(dc,383,L"Accelerator",wtPedal(p,0,d->raw[p->gas]),0);
   wtMeter(dc,468,L"Brake",wtPedal(p,1,d->raw[p->brake]),0);
   int n=0;for(int i=0;i<WT_KEYS;i++)if(p->keys[i]>=0)n++;
   swprintf(s,128,L"%d buttons mapped    /    %ls",n,p->gas==p->brake?L"Combined pedals":L"Separate pedals");
   label(dc,680,550,18,0,ICE,s);
 }else{
   for(int i=0;i<d->n&&i<8;i++){
    swprintf(s,128,L"%02d",i);int y=297+36*i;label(dc,680,y,18,0,WHITE,s);
    pause_fill(dc,722,y+6,314,9,SLATE);
    int v=(d->raw[i]+32768)*313/65535;
    pause_fill(dc,722+v,y+2,4,17,GOLD);
    swprintf(s,128,L"%d",d->raw[i]);label(dc,1051,y,17,0,ICE,s);
   }
 }
 label(dc,74,676,20,0,WHITE,d->leverStep?L"Shift   Assign       Delete   Clear       Esc   Cancel":d->button>=0?L"Wheel button   Assign       Enter   Skip       Esc   Done":
     stage==5?L"Enter   Save and return        R   Recalibrate        Esc   Cancel":
     L"Enter   Capture position        R   Start over        Esc   Cancel");
}
/* Return 1 on save, 0 on cancel, -1 if the window closes. */
static void wtBindLever(WTDraft *d,int button){
 if(button<0||button>=128)return;
 if(d->leverStep==1){
   d->leverFirst=button+1;d->leverStep=2;d->notice=NULL;
 }else if(d->leverStep==2){
   if(d->leverFirst==button+1){d->notice=L"Use another position for downshift.";return;}
   d->p.lever[0]=d->leverFirst;d->p.lever[1]=button+1;
   d->leverStep=0;d->notice=L"Shifter mapped. Press Enter to save.";
 }
}
static int wtSetup(HDC dc,SDL_Renderer *renderer,SDL_Texture *tex,void *pixels){
 WTDraft drafts[WT_SLOTS]={0},d;wtStart(&d,0);
 SDL_Joystick *js=NULL,*lever=wtOpenLever();char guid[33];wchar_t name[128]={0};
 int scanAgain=1,done=0,rc=0;
 while(!done){
   if(scanAgain){
     int i=wtFind();scanAgain=0;
     if(i>=0&&(js=SDL_JoystickOpen(i))!=NULL){
       wtDeviceGuid(i,guid);wtStart(&d,SDL_JoystickNumAxes(js));
       const char *nm=SDL_JoystickName(js);
       if(!nm||!MultiByteToWideChar(CP_UTF8,0,nm,-1,name,128))swprintf(name,128,wtModel(i)==300?L"Thrustmaster T%dRS":L"Logitech G%d",wtModel(i));
       wtDrafts(drafts,&d,guid,d.n);
     }
     wtReport(i,js);
   }
   SDL_PumpEvents();
   if(lever&&!SDL_JoystickGetAttached(lever)){
     SDL_JoystickClose(lever);lever=NULL;d.leverStep=0;
   }
   d.leverConnected=lever!=NULL;
   if(js&&!SDL_JoystickGetAttached(js)){SDL_JoystickClose(js);js=NULL;wtStart(&d,0);}
   if(js)for(int j=0;j<d.n;j++)d.raw[j]=SDL_JoystickGetAxis(js,j);
   SDL_Event e;
   while(!done&&SDL_PollEvent(&e)){
     if(e.type==SDL_QUIT){rc=-1;done=1;break;}
     if(e.type==SDL_JOYBUTTONDOWN&&js&&lever&&d.leverStep&&
        e.jbutton.which==SDL_JoystickInstanceID(lever)){
       wtBindLever(&d,e.jbutton.button);continue;
     }
     if(e.type==SDL_JOYBUTTONDOWN&&js&&d.button>=0&&e.jbutton.which==SDL_JoystickInstanceID(js)){
       wtBind(&d,e.jbutton.button);continue;
     }
     if(e.type!=SDL_KEYDOWN||e.key.repeat)continue;
     SDL_Keycode key=e.key.keysym.sym;
     if(key==SDLK_ESCAPE){
       if(d.leverStep){d.leverStep=0;d.notice=NULL;}
       else if(d.button>=0)d.button=-1;else done=1;
       continue;
     }
     int accept=key==SDLK_RETURN||key==SDLK_KP_ENTER;
     if(!js){if(accept)scanAgain=1;continue;}
     if(key==SDLK_DELETE&&d.stage==5&&d.button<0){
       d.leverStep=0;d.p.lever[0]=d.p.lever[1]=0;d.notice=L"Shifter cleared. Press Enter to save.";continue;
     }
     if(d.leverStep)continue;
     if(key>=SDLK_1&&key<=SDLK_3){wtSwitch(drafts,&d,key-SDLK_1);continue;}
     if(key>=SDLK_KP_1&&key<=SDLK_KP_3){wtSwitch(drafts,&d,key-SDLK_KP_1);continue;}
     if(key==SDLK_r){
       int slot=d.slot,saved=d.saved;wtStart(&d,d.n);
       d.slot=slot;d.saved=saved;continue;
     }
     if(d.button>=0){if(accept)wtBind(&d,-1);continue;}
     if(d.stage<5){if(accept)wtCapture(&d);continue;}
     if(key==SDLK_s){
       if(!lever)lever=wtOpenLever();
       wtReport(wtFind(),js);d.leverStep=lever?1:0;
       d.notice=lever?NULL:L"Connect the TH8A by USB, then press S.";
       continue;
     }
     if(key==SDLK_b){d.button=0;d.notice=NULL;}
     if(key==SDLK_p)d.p.seat^=1;
     if(key==SDLK_f)d.p.gain=d.p.gain==0?5:d.p.gain==5?10:d.p.gain==10?20:0;
     if(accept){
       if(!wtValid(&d.p,d.n)||!wtSaveAt(guid,&d.p,d.slot)||!wtInstall(guid,&d.p)){
         d.notice=L"Could not save. Check the Local folder.";continue;
       }
       done=rc=1;
     }
   }
   if(!done){
    wtDraw(dc,&d,js?name:NULL);GdiFlush();SDL_UpdateTexture(tex,NULL,pixels,3840*4);
    SDL_RenderClear(renderer);SDL_RenderCopy(renderer,tex,NULL,NULL);SDL_RenderPresent(renderer);
    SDL_Delay(33);
   }
 }
 if(lever)SDL_JoystickClose(lever);
 if(js)SDL_JoystickClose(js);
 return rc;
}
