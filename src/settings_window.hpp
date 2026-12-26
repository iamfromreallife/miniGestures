#pragma once
#include "export_filename.hpp"
// An independent modeless settings window. No main-window controls are moved or
// reparented; the gesture editor retains its selection, geometry and draft.
static constexpr DWORD settingsStyle=mainStyle&~(0x00040000u|0x00010000u);
static constexpr DWORD settingsExStyle=0;
static int settingsDpi=96;
static HFONT settingsFont=nullptr;
static bool settingsBusy=false,settingsLayoutBusy=false;
static PROC settingsOld[164]{};
static bool settingsHover[164]{},settingsDown[164]{};
static const int settingsRows[]={LABLANG,LANGBOX,LABTHEME,THEMEBOX,LABUPDATE,UPDATEBOX,UPDATEBTN,UPDATEVERSIONS,LABBUTTON,BUTTONBOX,LABTHRESH,THRESHBOX,LABSENSE,SENSEBOX,LABSENSHELP,LABGESTURETIMEOUT,GESTURETIMEOUT,TOPBOX,CONFIRMBOX,INDICATORBOX,LABINDICATORSECONDS,INDICATORSECONDS,FULLSCREENBOX,TASKBARBOX,OVERBOX,LABTRAILCOLOR,TRAILCOLOR,TRAILPICK,TRAILRESET,LABTRAILWIDTH,TRAILWIDTH,REMOTEINPUTBOX,CLOSEBOX,STARTBOX,STARTWINBOX,ADMINBOX,ADMINHELP,ADMINSTATUS,CAPTUREBTN,IMPORTBTN,EXPORTBTN};
static int spx(int x){return (x*settingsDpi+48)/96;}
static int sdip(int x){return (x*96+settingsDpi-1)/settingsDpi;}
static HWND sc(int id){return settingsControls[id];}
static void st(int id,const W*text){if(sc(id))SetWindowTextW(sc(id),text);}
static const W* captureButtonLabel(int state){
 static const W* const labels[3][6]={{L"Capture log",L"Capturar registo",L"Capturar registro",L"Capturer le journal",L"Protokoll erfassen",L"Acquisisci registro"},{L"Stop capture",L"Parar captura",L"Detener captura",L"Arrêter la capture",L"Aufzeichnung stoppen",L"Interrompi acquisizione"},{L"Save capture",L"Guardar captura",L"Guardar captura",L"Enregistrer la capture",L"Aufzeichnung speichern",L"Salva acquisizione"}};
 return labels[state][clamp(cfg.lang,0,5)];
}
static void refreshCaptureButton(){st(CAPTUREBTN,captureButtonLabel(mgdiag::enabled()?1:mgdiag::pending()?2:0));InvalidateRect(sc(CAPTUREBTN),nullptr,0);}

static void sn(int id,int n){W b[24];number(b,n);st(id,b);}
static int sget(int id){W b[24]{};GetWindowTextW(sc(id),b,24);return num(b);}
static int sselect(int id){return (int)SendMessageW(sc(id),0x147,0,0);}
static bool schecked(int id){return SendMessageW(sc(id),0xf0,0,0)==1;}
static void scheck(int id,bool on){SendMessageW(sc(id),0xf1,on?1:0,0);}
static void sset(int id,int n){SendMessageW(sc(id),0x14e,n,0);}
// Reuse the existing renderer synchronously, with the settings window's own
// font, DPI and hover state. No message pumping occurs inside this scope.
struct SettingsPaintScope{int d,id;HFONT f;bool hover,down;SettingsPaintScope(int i):d(dpi),id(i),f(font),hover(flatHover[i]),down(flatDown[i]){dpi=settingsDpi;font=settingsFont;flatHover[i]=settingsHover[i];flatDown[i]=settingsDown[i];}~SettingsPaintScope(){dpi=d;font=f;flatHover[id]=hover;flatDown[id]=down;}};
static LR CB settingsControlProc(HWND h,UINT m,WP w,LP l){int id=GetDlgCtrlID(h);if(id<0||id>=164||!settingsOld[id])return DefWindowProcW(h,m,w,l);PROC original=settingsOld[id];bool face=flatCheck(id)||flatCombo(id);
 if(m==0x200&&!settingsHover[id]){settingsHover[id]=true;TrackMouse t{sizeof(t),2,h,0};TrackMouseEvent(&t);InvalidateRect(h,nullptr,0);}else if(m==0x2a3){settingsHover[id]=false;InvalidateRect(h,nullptr,0);}else if(m==0x201){settingsDown[id]=true;InvalidateRect(h,nullptr,0);}else if(m==0x202||m==0x215){settingsDown[id]=false;InvalidateRect(h,nullptr,0);}
 if(face&&m==0x14)return 1;
 if(face&&m==0xf){PAINT p{};HDC dc=BeginPaint(h,&p);{SettingsPaintScope local(id);flatFace(h,dc,id);}EndPaint(h,&p);return 0;}
 if(face&&m==0x318){SettingsPaintScope local(id);flatFace(h,(HDC)w,id);return 0;}
 if(flatCombo(id)&&m==0x134&&fieldBrush){SetTextColor((HDC)w,ink);SetBkColor((HDC)w,fieldFill);return (LR)fieldBrush;}
 if(flatCombo(id)&&(m==0x201||m==0x100||m==0x104||(m==0x14f&&w)))installComboPopup(h);
 LR result=CallWindowProcW(original,h,m,w,l);if(face&&(m==0x7||m==0x8||m==0xa||m==0xc||m==0x30||m==0x5||m==0x100||m==0x101||m==0x104||m==0x105||m==0xf1||m==0x14e||m==0x143||m==0x14b||m==0x14f||m==0x201||m==0x202||m==0x207||m==0x20a||m==0x215))InvalidateRect(h,nullptr,0);
 // Match the editor combo's synchronous focus repaint, including the
 // settings-specific font and DPI through its WM_PAINT handler.
 if(flatCombo(id)&&(m==0x7||m==0x8))UpdateWindow(h);
 return result;
}
static void settingsFontRefresh(){HFONT f=CreateFontW(-spx(12),0,0,0,400,0,0,0,1,0,0,5,0,L"Segoe UI");if(!f)return;HFONT old=settingsFont;settingsFont=f;for(int id:settingsRows)if(sc(id)){SendMessageW(sc(id),0x30,(WP)f,1);if(flatCombo(id)){SendMessageW(sc(id),0x153,(WP)-1,spx(17));SendMessageW(sc(id),0x153,0,spx(21));}if(flatEdit(id))SendMessageW(sc(id),0xd3,3,(LP)(spx(3)|(spx(3)<<16)));}if(old)DeleteObject(old);}
static void updateSettingsTheme(){if(!settingsWnd)return;themeCaption(settingsWnd);themeNative(settingsWnd);for(int id:settingsRows)if(sc(id)){themeNative(sc(id));InvalidateRect(sc(id),nullptr,1);}InvalidateRect(settingsWnd,nullptr,1);}
static bool createSettingsControls(){for(int id:settingsRows){const W* cls=L"STATIC";DWORD style=(id==LABSENSHELP||id==ADMINHELP||id==ADMINSTATUS)?0:0x200;
 if(flatCombo(id)){cls=L"COMBOBOX";style=0x10000|0x200000|3|0x10|0x200|0x400;}
 else if(flatCheck(id)){cls=L"BUTTON";style=0x10000|3;}
 else if(flatEdit(id)){cls=L"EDIT";style=0x10000|0x80|((id==INDICATORSECONDS||id==GESTURETIMEOUT)?0x2000:0);}
 else if(id==TRAILPICK||id==TRAILRESET||id==EXPORTBTN||id==IMPORTBTN||id==CAPTUREBTN||id==UPDATEBTN){cls=L"BUTTON";style=0x10000|0xb;}
 settingsControls[id]=CreateWindowExW(0,cls,L"",0x50000000|style,0,0,1,1,settingsWnd,PTR(id),inst,nullptr);if(!sc(id))return false;
 if(flatEdit(id))SendMessageW(sc(id),0xc5,id==TRAILCOLOR?7:id==GESTURETIMEOUT?5:(id==TRAILWIDTH||id==INDICATORSECONDS)?2:3,0);
 if(flatCheck(id)||flatCombo(id)||(style&15)==11)settingsOld[id]=(PROC)SetWindowLongPtrW(sc(id),-4,(ip)settingsControlProc);
 if(flatCombo(id))installComboPopup(sc(id));
 }settingsFontRefresh();return settingsFont!=nullptr;}
static void loadSettingsForm(){if(!settingsWnd)return;settingsLoading=true;SetWindowTextW(settingsWnd,et(GENERAL_TAB));
 for(int id:settingsRows){if(id==UPDATEBOX){SendMessageW(sc(id),0x14b,0,0);for(int j=1;j<=3;j++)SendMessageW(sc(id),0x143,0,(LP)updateText(j));}else if(id==LABUPDATE){st(id,updateText(9));}else if(id==UPDATEBTN||id==UPDATEVERSIONS){updateButton();}else if(flatCombo(id)){SendMessageW(sc(id),0x14b,0,0);int n=(int)SendMessageW(ctrl(id),0x146,0,0);for(int j=0;j<n;j++){W b[256]{};if(SendMessageW(ctrl(id),0x149,j,0)<256){SendMessageW(ctrl(id),0x148,j,(LP)b);SendMessageW(sc(id),0x143,0,(LP)b);}}}else if(id==CAPTUREBTN){refreshCaptureButton();}else if(id==REMOTEINPUTBOX){const W* const labels[]={L"Allow gestures from remote desktop software",L"Permitir gestos de software de ambiente de trabalho remoto",L"Permitir gestos de software de escritorio remoto",L"Autoriser les gestes depuis un logiciel de bureau à distance",L"Gesten von Remotedesktop-Software zulassen",L"Consenti gesti da software di desktop remoto"};st(id,labels[cfg.lang]);}else if(id==LABGESTURETIMEOUT){const W* const labels[]={L"Gesture timeout (ms, 0 = off)",L"Tempo limite do gesto (ms, 0 = desligado)",L"Tiempo límite del gesto (ms, 0 = no)",L"Délai du geste (ms, 0 = désactivé)",L"Gesten-Zeitlimit (ms, 0 = aus)",L"Tempo limite gesto (ms, 0 = off)"};st(id,labels[cfg.lang]);}else if(id==LABINDICATORSECONDS){const W* labels[]={L"Duration (s)",L"Duração (s)",L"Duración (s)",L"Durée (s)",L"Dauer (s)",L"Durata (s)"};st(id,labels[cfg.lang]);}else if(!flatEdit(id)){W b[512]{};get(id,b,512);st(id,b);}}
 sset(LANGBOX,cfg.lang);sset(THEMEBOX,cfg.theme);sset(UPDATEBOX,cfg.updateMode);sset(BUTTONBOX,cfg.button);sn(THRESHBOX,cfg.threshold);sn(SENSEBOX,cfg.sensitivity);sn(GESTURETIMEOUT,cfg.gestureTimeoutMs);scheck(TOPBOX,cfg.alwaysOnTop);scheck(CONFIRMBOX,!cfg.skipDeleteConfirm);scheck(INDICATORBOX,cfg.showGestureNames);sn(INDICATORSECONDS,clamp(cfg.indicatorSeconds,1,60));scheck(TASKBARBOX,cfg.taskbarGestures);scheck(FULLSCREENBOX,cfg.disableFullscreenGestures);scheck(OVERBOX,cfg.overlay);scheck(REMOTEINPUTBOX,cfg.allowRemoteInput);scheck(CLOSEBOX,cfg.closeTray);scheck(STARTBOX,cfg.startTray);scheck(STARTWINBOX,cfg.startWithWindows);scheck(ADMINBOX,cfg.adminWindows);W color[8];trailHex(effectiveTrailColor(cfg.trailColor),color);st(TRAILCOLOR,color);draftTrailAuto=cfg.trailColor<0;sn(TRAILWIDTH,cfg.trailWidth);settingsLoading=false;}
static int settingsTextWidth(HDC dc,int id){W b[512]{};GetWindowTextW(sc(id),b,512);POINT z{};GetTextExtentPoint32W(dc,b,len(b),&z);return sdip(z.x);}
static int settingsTextHeight(HDC dc,int id,int width){W b[512]{};GetWindowTextW(sc(id),b,512);RECT r{0,0,spx(maxn(1,width)),0};DrawTextW(dc,b,-1,&r,0x400|0x10|0x800);return maxn(18,sdip(r.bottom)+2);}
// Store the exact outer rectangles instead of estimating them from the inset edit HWND.
static RECT settingsEditFrames[164]{};
static RECT settingsEditFrame(HWND edit){return settingsEditFrames[GetDlgCtrlID(edit)];}
static void rememberSettingsPosition(){if(!settingsWnd||settingsLayoutBusy||!geometryReady||!configValid||!IsWindowVisible(settingsWnd)||IsIconic(settingsWnd)||IsZoomed(settingsWnd))return;RECT r{};if(!GetWindowRect(settingsWnd,&r))return;if(!cfg.settingsPositionSaved||cfg.settingsX!=r.left||cfg.settingsY!=r.top){cfg.settingsPositionSaved=1;cfg.settingsX=r.left;cfg.settingsY=r.top;geometryDirty=true;if(!exiting)SetTimer(controllerwnd,95,750,nullptr);}}
static void layoutSettings(int preferredX,int preferredY,bool center){if(!settingsWnd||settingsLayoutBusy||!settingsFont)return;settingsLayoutBusy=true;HDC dc=GetDC(settingsWnd);if(!dc){settingsLayoutBusy=false;return;}H old=SelectObject(dc,settingsFont);
 const int margin=12,gap=4,pitch=26,fh=22;int lab=0;for(int id:settingsLabels)lab=maxn(lab,settingsTextWidth(dc,id));lab=maxn(lab,settingsTextWidth(dc,LABUPDATE));lab=maxn(lab,settingsTextWidth(dc,LABGESTURETIMEOUT));lab+=14;
 int ex=settingsTextWidth(dc,EXPORTBTN)+14,im=settingsTextWidth(dc,IMPORTBTN)+14,pick=settingsTextWidth(dc,TRAILPICK)+14,reset=settingsTextWidth(dc,TRAILRESET)+14;
 int updateButtonWidth=0,updateComboWidth=0;for(int i=0;i<3;i++){int kind=i==0?0:i==1?4:8;POINT z{};const W* t=updateText(kind);GetTextExtentPoint32W(dc,t,len(t),&z);updateButtonWidth=maxn(updateButtonWidth,sdip(z.x)+18);t=updateText(i+1);GetTextExtentPoint32W(dc,t,len(t),&z);updateComboWidth=maxn(updateComboWidth,sdip(z.x)+30);}int capture=0;for(int i=0;i<3;i++){const W* label=captureButtonLabel(i);POINT z{};GetTextExtentPoint32W(dc,label,len(label),&z);capture=maxn(capture,sdip(z.x)+18);}int footer=capture+ex+im+3*gap;
 int fw=maxn(420,maxn(footer,lab+pick+reset+104));for(int id:settingsRows)if(flatCheck(id))fw=maxn(fw,settingsTextWidth(dc,id)+28);// Reserve room for the shield and the two aligned permission notes.
 int durationLabel=settingsTextWidth(dc,LABINDICATORSECONDS)+8,durationEdit=48;fw=maxn(fw,settingsTextWidth(dc,INDICATORBOX)+28+durationLabel+durationEdit+3*gap);
 int adminWidth=settingsTextWidth(dc,ADMINBOX)+26+adminIconInset;
 fw=maxn(fw,adminWidth+6+minn(240,maxn(settingsTextWidth(dc,ADMINHELP),settingsTextWidth(dc,ADMINSTATUS))));
 fw=maxn(fw,lab+updateButtonWidth+gap+updateComboWidth);const W* versionValues[]={L"88888.88888.88888",updateText(4),updateText(13)};for(const W* value:versionValues){W status[256]{};versionStatusText(status,256,value);POINT z{};GetTextExtentPoint32W(dc,status,len(status),&z);fw=maxn(fw,lab+sdip(z.x)+8);}int width=fw+2*margin,fx=margin+lab,ed=fw-lab,y=margin;
 auto placeS=[&](int id,int x,int top,int w,int h){SetWindowPos(sc(id),nullptr,spx(x),spx(top),spx(maxn(1,w)),spx(h),4|16);};
 POINT textSize{};GetTextExtentPoint32W(dc,L"Ag",2,&textSize);
 auto placeEdit=[&](int id,int x,int top,int w){RECT outer{spx(x),spx(top),spx(x+w),spx(top+fh)};settingsEditFrames[id]=outer;placeNativeEdit(sc(id),settingsWnd,outer,spx(4),spx(4),maxn(1,textSize.y),maxn(1,spx(2)));};
 auto row=[&](int l,int f){placeS(l,margin,y,lab-8,fh);if(flatEdit(f))placeEdit(f,fx,y,ed);else placeS(f,fx,y,ed,190);y+=pitch;};
 row(LABLANG,LANGBOX);row(LABTHEME,THEMEBOX);placeS(LABUPDATE,margin,y,lab-8,fh);placeS(UPDATEBOX,fx,y,ed-updateButtonWidth-gap,120);placeS(UPDATEBTN,margin+fw-updateButtonWidth,y,updateButtonWidth,fh);y+=pitch;placeS(UPDATEVERSIONS,fx,y,ed,fh);y+=pitch;row(LABBUTTON,BUTTONBOX);row(LABTHRESH,THRESHBOX);row(LABSENSE,SENSEBOX);int helpH=settingsTextHeight(dc,LABSENSHELP,ed);placeS(LABSENSHELP,fx,y,ed,helpH);y+=helpH+9;row(LABGESTURETIMEOUT,GESTURETIMEOUT);
 const int boxes[]={TOPBOX,CONFIRMBOX,INDICATORBOX,FULLSCREENBOX,TASKBARBOX,OVERBOX,REMOTEINPUTBOX,CLOSEBOX,STARTBOX,STARTWINBOX,ADMINBOX};for(int id:boxes){int top=y;placeS(id,margin,y,fw,21);y+=25;if(id==INDICATORBOX){int dx=margin+fw-durationEdit;placeS(id,margin,top,fw-durationEdit-durationLabel-2*gap,21);placeS(LABINDICATORSECONDS,dx-durationLabel-gap,top,durationLabel,21);placeEdit(INDICATORSECONDS,dx,top,durationEdit);}if(id==OVERBOX){int input=maxn(48,ed-pick-reset-2*gap);placeS(LABTRAILCOLOR,margin,y,lab-8,fh);placeEdit(TRAILCOLOR,fx,y,input);placeS(TRAILPICK,fx+input+gap,y,pick,fh);placeS(TRAILRESET,fx+input+pick+2*gap,y,reset,fh);y+=pitch;row(LABTRAILWIDTH,TRAILWIDTH);}if(id==ADMINBOX){int cw=minn(fw-80,adminWidth),hw=fw-cw-6,hx=margin+cw+6;placeS(id,margin,top,cw,21);if(isElevated()){ShowWindow(sc(ADMINHELP),0);int sh=settingsTextHeight(dc,ADMINSTATUS,hw);placeS(ADMINSTATUS,hx,top+2,hw,sh);ShowWindow(sc(ADMINSTATUS),1);y=maxn(y,top+2+sh);}else{ShowWindow(sc(ADMINHELP),1);int hh=settingsTextHeight(dc,ADMINHELP,hw);placeS(ADMINHELP,hx,top+2,hw,hh);int sy=top+2+hh+2;int sh=settingsTextHeight(dc,ADMINSTATUS,hw);placeS(ADMINSTATUS,hx,sy,hw,sh);ShowWindow(sc(ADMINSTATUS),1);y=maxn(y,sy+sh);}}}
 y+=12;placeS(CAPTUREBTN,margin,y,capture,23);placeS(IMPORTBTN,margin+fw-ex-gap-im,y,im,23);placeS(EXPORTBTN,margin+fw-ex,y,ex,23);int height=y+23+margin;
 SelectObject(dc,old);ReleaseDC(settingsWnd,dc);RECT outer{0,0,spx(width),spx(height)};using Adjust=B(*)(RECT*,DWORD,B,DWORD,UINT);auto adjust=(Adjust)GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi");if(!adjust||!adjust(&outer,settingsStyle,0,settingsExStyle,settingsDpi)){RECT a{},b{};GetWindowRect(settingsWnd,&a);GetClientRect(settingsWnd,&b);outer={0,0,spx(width)+maxn(0,a.right-a.left-b.right),spx(height)+maxn(0,a.bottom-a.top-b.bottom)};}
 int ow=outer.right-outer.left,oh=outer.bottom-outer.top;MONITOR mon{sizeof(mon)};H monitor=MonitorFromPoint({preferredX,preferredY},2);if(GetMonitorInfoW(monitor,&mon)){if(center){preferredX-=ow/2;preferredY-=oh/2;if(IsWindowVisible(mainwnd)&&!IsIconic(mainwnd)){RECT parent{};if(GetWindowRect(mainwnd,&parent)){if(parent.right+spx(8)+ow<=mon.rcWork.right)preferredX=parent.right+spx(8);else if(parent.left-spx(8)-ow>=mon.rcWork.left)preferredX=parent.left-spx(8)-ow;}}}preferredX=clamp(preferredX,mon.rcWork.left,maxn(mon.rcWork.left,mon.rcWork.right-ow));preferredY=clamp(preferredY,mon.rcWork.top,maxn(mon.rcWork.top,mon.rcWork.bottom-oh));}else if(center){preferredX-=ow/2;preferredY-=oh/2;}
 SetWindowPos(settingsWnd,nullptr,preferredX,preferredY,ow,oh,4|16);settingsLayoutBusy=false;rememberSettingsPosition();InvalidateRect(settingsWnd,nullptr,1);
}
static void relayoutSettings(){if(!settingsWnd)return;RECT r{};GetWindowRect(settingsWnd,&r);layoutSettings(r.left,r.top,false);}
static bool settingsLayoutFits(){if(!settingsWnd)return false;RECT r{};GetClientRect(settingsWnd,&r);for(int id:settingsRows){if(!sc(id))return false;if(id==ADMINHELP&&isElevated())continue;RECT q{};GetWindowRect(sc(id),&q);POINT a{q.left,q.top},b{q.right,q.bottom};ScreenToClient(settingsWnd,&a);ScreenToClient(settingsWnd,&b);if(a.x<0||a.y<0||b.x>r.right+1||b.y>r.bottom+1)return false;if(flatEdit(id)){RECT f=settingsEditFrames[id];if(f.left<0||f.top<0||f.right>r.right||f.bottom>r.bottom||a.x<=f.left||a.y<=f.top||b.x>=f.right||b.y>=f.bottom)return false;}}RECT remote{},close{};if(!GetWindowRect(sc(REMOTEINPUTBOX),&remote)||!GetWindowRect(sc(CLOSEBOX),&close)||remote.bottom>close.top||absn(close.top-remote.top-spx(25))>1)return false;RECT color=settingsEditFrames[TRAILCOLOR],size=settingsEditFrames[TRAILWIDTH];if(size.top-color.bottom<spx(4)-1)return false;RECT pick{};GetWindowRect(sc(TRAILPICK),&pick);POINT pickStart{pick.left,pick.top};ScreenToClient(settingsWnd,&pickStart);if(pickStart.x-color.right<spx(4)-1)return false;RECT state{},option{};if(!GetWindowRect(sc(ADMINSTATUS),&state)||!GetWindowRect(sc(ADMINBOX),&option))return false;if(isElevated()){if(IsWindowVisible(sc(ADMINHELP))||state.left<option.right||(state.top<option.top+spx(2)-1||state.top>option.top+spx(2)+1))return false;return true;}RECT help{};if(!GetWindowRect(sc(ADMINHELP),&help))return false;if(help.left!=state.left||help.right!=state.right||state.top<help.bottom||state.top-help.bottom>spx(2)+1||help.left<option.right)return false;return true;}
// During a settings-owned confirmation or file dialog only, disable the main
// window so a nested message pump cannot mutate the configuration transaction.
struct SettingsTransaction{bool enabled;SettingsTransaction(bool disableMain=true):enabled(disableMain&&IsWindowEnabled(mainwnd)!=0){settingsBusy=true;if(enabled)EnableWindow(mainwnd,0);}~SettingsTransaction(){settingsBusy=false;if(enabled&&IsWindow(mainwnd)&&!exiting)EnableWindow(mainwnd,1);}};
static void settingsApplied(bool replaceEditor,bool languageChanged=false){if(replaceEditor){choosefirst();refresh();}else{int ids[]={BUTTONBOX,MODBOX,TRIGGERBOX,EXECBOX,MODEBOX};int values[5];for(int i=0;i<5;i++)values[i]=selection(ids[i]);if(languageChanged&&gstview())saveactionfields();applyTheme();labels();for(int i=0;i<5;i++)if(values[i]>=0)select(ids[i],values[i]);if(languageChanged&&gstview()){actionfields();refreshShapeCards();}relayout();refreshSearchCue();for(int id=TAB0;id<=SETBTN;id++)InvalidateRect(ctrl(id),nullptr,0);status(tr(STATUS_SAVED));}if(settingsWnd){loadSettingsForm();relayoutSettings();updateSettingsTheme();}if(!cfg.showGestureNames)hideIndicator();syncUpdateTimer();scheduleConflictCheck();}
// Numeric and color controls may temporarily be incomplete while typing.
// Keep the last valid value on disk; do not let an unfinished field block
// a valid checkbox or dropdown change.
static bool settingNumber(int id,int lo,int hi,int& result){
 W b[24]{};GetWindowTextW(sc(id),b,24);if(!*b)return false;
 int value=0;for(int i=0;b[i];++i){if(b[i]<L'0'||b[i]>L'9'||value>100000)return false;value=value*10+b[i]-L'0';}
 if(value<lo||value>hi)return false;result=value;return true;
}
static int settingValue(int id,int lo,int hi,int fallback){int n;return settingNumber(id,lo,hi,n)?n:fallback;}
static void restoreInvalidSetting(int id){
 int lo=0,hi=0,value=0,ignored=0;
 switch(id){
 case THRESHBOX:lo=5;hi=200;value=cfg.threshold;break;
 case SENSEBOX:lo=0;hi=100;value=cfg.sensitivity;break;
 case TRAILWIDTH:lo=1;hi=24;value=cfg.trailWidth;break;
 case INDICATORSECONDS:lo=1;hi=60;value=cfg.indicatorSeconds;break;
 case GESTURETIMEOUT:lo=0;hi=maxGestureTimeoutMs;value=cfg.gestureTimeoutMs;break;
 case TRAILCOLOR:{W b[16]{};GetWindowTextW(sc(id),b,16);if(parseTrailHex(b,ignored))return;
  W hex[8];trailHex(effectiveTrailColor(cfg.trailColor),hex);settingsLoading=true;st(id,hex);draftTrailAuto=cfg.trailColor<0;settingsLoading=false;return;}
 default:return;
 }
 if(!settingNumber(id,lo,hi,ignored)){settingsLoading=true;sn(id,value);settingsLoading=false;}
}
static bool saveSettingsForm(){
 if(!settingsWnd||!configValid)return false;
 W colorText[16]{};GetWindowTextW(sc(TRAILCOLOR),colorText,16);int color=0;
 bool colorValid=parseTrailHex(colorText,color);
 int storedColor=draftTrailAuto?-1:colorValid?color:cfg.trailColor;
 int width=settingValue(TRAILWIDTH,1,24,cfg.trailWidth);
 bool start=schecked(STARTWINBOX),admin=schecked(ADMINBOX),changed=admin!=bool(cfg.adminWindows);int oldStart=cfg.startWithWindows,oldAdmin=cfg.adminWindows;bool taskChange=start!=bool(oldStart)||(changed&&(start||oldStart));
 if(changed&&MessageBoxW(settingsWnd,et(RESTART_ADMIN_E),L"miniGestures",0x24|0x100)!=6){scheck(ADMINBOX,oldAdmin);return false;}
 if(taskChange){bool elevate=!isElevated()&&(admin||oldAdmin);int rc=configureStartupTask(start,admin,elevate);if(rc==10&&!elevate&&!isElevated())rc=configureStartupTask(start,admin,true);if(rc){scheck(ADMINBOX,oldAdmin);scheck(STARTWINBOX,oldStart);MessageBoxW(settingsWnd,et(STARTUP_ERROR_E),L"miniGestures",0x10);return false;}}
 // Only scalar settings are changed. Keep a small rollback copy, not all gestures.
 int old[]={cfg.startWithWindows,cfg.adminWindows,cfg.theme,cfg.lang,cfg.button,cfg.threshold,cfg.sensitivity,cfg.overlay,cfg.taskbarGestures,cfg.disableFullscreenGestures,cfg.trailColor,cfg.trailWidth,cfg.closeTray,cfg.startTray,cfg.skipDeleteConfirm,cfg.alwaysOnTop,cfg.showGestureNames,cfg.updateMode,cfg.indicatorSeconds,cfg.gestureTimeoutMs,cfg.allowRemoteInput};
 int* fields[]={&cfg.startWithWindows,&cfg.adminWindows,&cfg.theme,&cfg.lang,&cfg.button,&cfg.threshold,&cfg.sensitivity,&cfg.overlay,&cfg.taskbarGestures,&cfg.disableFullscreenGestures,&cfg.trailColor,&cfg.trailWidth,&cfg.closeTray,&cfg.startTray,&cfg.skipDeleteConfirm,&cfg.alwaysOnTop,&cfg.showGestureNames,&cfg.updateMode,&cfg.indicatorSeconds,&cfg.gestureTimeoutMs,&cfg.allowRemoteInput};
 int next[]={int(start),int(admin),clamp(sselect(THEMEBOX),0,2),clamp(sselect(LANGBOX),0,5),clamp(sselect(BUTTONBOX),1,5),settingValue(THRESHBOX,5,200,cfg.threshold),settingValue(SENSEBOX,0,100,cfg.sensitivity),int(schecked(OVERBOX)),int(schecked(TASKBARBOX)),int(schecked(FULLSCREENBOX)),storedColor,width,int(schecked(CLOSEBOX)),int(schecked(STARTBOX)),int(!schecked(CONFIRMBOX)),int(schecked(TOPBOX)),int(schecked(INDICATORBOX)),clamp(sselect(UPDATEBOX),0,2),settingValue(INDICATORSECONDS,1,60,cfg.indicatorSeconds),settingValue(GESTURETIMEOUT,0,maxGestureTimeoutMs,cfg.gestureTimeoutMs),int(schecked(REMOTEINPUTBOX))};
 static_assert(sizeof(old)==sizeof(next)&&sizeof(fields)/sizeof(fields[0])==sizeof(next)/sizeof(next[0]));
 if(!memcmp(old,next,sizeof(old)))return true;
 for(int i=0;i<(int)(sizeof(fields)/sizeof(fields[0]));i++)*fields[i]=next[i];if(!saveconfig(cfg,configpath)){for(int i=0;i<(int)(sizeof(fields)/sizeof(fields[0]));i++)*fields[i]=old[i];if(taskChange)configureStartupTask(oldStart,oldAdmin,!isElevated()&&(admin||oldAdmin));loadSettingsForm();MessageBoxW(settingsWnd,tr(STATUS_ERROR),L"miniGestures",0x10);return false;}
 configValid=true;geometryDirty=firstSave=false;publish(cfg);hotkeys();
 // No relayout, combo reset or theme repaint on ordinary edits. In
 // particular do not replace the text currently being typed.
 if(old[15]!=cfg.alwaysOnTop){SetWindowPos(mainwnd,PTR(cfg.alwaysOnTop?-1:-2),0,0,0,0,1|2|16);SetWindowPos(settingsWnd,PTR(cfg.alwaysOnTop?-1:-2),0,0,0,0,1|2|16);}
 if(old[2]!=cfg.theme||old[3]!=cfg.lang)settingsApplied(false,old[3]!=cfg.lang);
 else{status(tr(STATUS_SAVED));if(!cfg.showGestureNames)hideIndicator();if(old[17]!=cfg.updateMode)syncUpdateTimer();if(old[4]!=cfg.button)scheduleConflictCheck();}
 if(cfg.showGestureNames&&!old[16])showIndicator(L"miniGestures");
 if(changed&&admin!=isElevated()){W detail[640]{};if(!restartApplication(settingsWnd,admin,detail,640)){cfg.adminWindows=oldAdmin;cfg.startWithWindows=oldStart;if(taskChange)configureStartupTask(oldStart,oldAdmin,!isElevated()&&(admin||oldAdmin));persist();settingsApplied(false);W message[1024]{};cp(message,et(RESTART_FAILED_E),1024);if(*detail){cat(message,L"\n\n",1024);cat(message,detail,1024);}MessageBoxW(settingsWnd,message,L"miniGestures",0x10);return false;}remember();beginShutdown();DestroyWindow(controllerwnd);}return true;
}
static void autoSaveSettings(bool startup=false){
 if(settingsLoading||settingsBusy||exiting||popup||record||!IsWindowEnabled(mainwnd))return;
 SettingsTransaction guard(startup);saveSettingsForm();
}
static void settingsFile(bool exporting){W path[1024]{};if(exporting){LocalSystemTime now{};GetLocalTime(&now);mgexport::filename(path,now.year,now.month,now.day);}if(!filechoose(path,exporting,false,settingsWnd))return;if(exporting){if(!saveconfig(cfg,path))MessageBoxW(settingsWnd,tr(STATUS_ERROR),L"miniGestures",0x10);return;}if(MessageBoxW(settingsWnd,et(IMPORT_WARNING_E),L"miniGestures",4|0x30)!=6)return;Config temporary;Config* temp=&temporary;if(loadconfig(*temp,path)){temp->layoutRevision=1;temp->startWithWindows=cfg.startWithWindows;temp->adminWindows=cfg.adminWindows;temp->updateLastCheck=cfg.updateLastCheck;temp->ignoredUpdateMajor=cfg.ignoredUpdateMajor;temp->ignoredUpdateMinor=cfg.ignoredUpdateMinor;temp->ignoredUpdatePatch=cfg.ignoredUpdatePatch; // importing replaces the editor's data, but never the active main window's geometry
 temp->winx=cfg.winx;temp->winy=cfg.winy;temp->winw=cfg.winw;temp->winh=cfg.winh;temp->maximized=cfg.maximized;temp->settingsX=cfg.settingsX;temp->settingsY=cfg.settingsY;temp->settingsPositionSaved=cfg.settingsPositionSaved;temp->indicatorX=cfg.indicatorX;temp->indicatorY=cfg.indicatorY;temp->indicatorPositionSaved=cfg.indicatorPositionSaved;
 if(saveconfig(*temp,configpath)){cfg.swap(*temp);configValid=true;geometryDirty=firstSave=false;publish(cfg);hotkeys();appId=page==1&&cfg.na?cfg.a[0].id:0;appCategory=-1;conflictNoticeA=conflictNoticeB=0;SetWindowPos(mainwnd,PTR(cfg.alwaysOnTop?-1:-2),0,0,0,0,1|2|16);SetWindowPos(settingsWnd,PTR(cfg.alwaysOnTop?-1:-2),0,0,0,0,1|2|16);settingsApplied(true);}else MessageBoxW(settingsWnd,tr(STATUS_ERROR),L"miniGestures",0x10);}else MessageBoxW(settingsWnd,tr(INVALID),L"miniGestures",0x10);}
static void captureLogCommand(){
 if(!mgdiag::enabled()&&!mgdiag::pending()){
  if(!mgdiag::start()){MessageBoxW(settingsWnd,tr(STATUS_ERROR),L"miniGestures",0x10);return;}
  MG_LOG("capture started engineEnabled gestures apps exclusions activationButton elevated",cfg.enabled,cfg.ng,cfg.na,cfg.ne,cfg.button,isElevated());
  if(metadataWake)SetEvent(metadataWake);if(hooktid)PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);refreshCaptureButton();return;
 }
 if(mgdiag::enabled()){MG_LOG("capture stopped by user");mgdiag::stop();if(hooktid)PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);}
 refreshCaptureButton();
 if(!resolve_dialogs()){MessageBoxW(settingsWnd,tr(STATUS_ERROR),L"miniGestures",0x10);return;}
 W path[1024]=L"miniGestures-capture.txt";OPENFILE of{};of.lStructSize=sizeof(of);of.hwndOwner=settingsWnd;of.lpstrFilter=L"Text log (*.txt)\0*.txt\0\0";of.lpstrFile=path;of.nMaxFile=1024;of.Flags=0x80000|0x800|0x1000|8|2;of.lpstrDefExt=L"txt";
 if(!GetSaveFileNameW(&of))return; // retain stopped recording on cancel
 if(!mgdiag::save(path)){MessageBoxW(settingsWnd,tr(STATUS_ERROR),L"miniGestures",0x10);return;}
 mgdiag::discard();refreshCaptureButton();
}
static LR CB settingsProc(HWND h,UINT m,WP w,LP l){LR uiState;if(nativeFocusState(h,m,w,l,uiState))return uiState;if(m==0x112&&((w&0xfff0)==0xf000||(w&0xfff0)==0xf030))return 0;if(m==0x3){rememberSettingsPosition();return 0;}if(m==0x232){rememberSettingsPosition();saveGeometry();return 0;}if(m==0x10){if(!settingsBusy){KillTimer(h,73);autoSaveSettings();rememberSettingsPosition();saveGeometry();DestroyWindow(h);}return 0;}if(m==0x113&&w==73){KillTimer(h,73);autoSaveSettings();return 0;}if(m==0x82){settingsWnd=nullptr;memset(settingsControls,0,sizeof(settingsControls));memset(settingsEditFrames,0,sizeof(settingsEditFrames));memset(settingsOld,0,sizeof(settingsOld));memset(settingsHover,0,sizeof(settingsHover));memset(settingsDown,0,sizeof(settingsDown));if(settingsFont){DeleteObject(settingsFont);settingsFont=nullptr;}return DefWindowProcW(h,m,w,l);}if(m==0x2e0){settingsDpi=LO(w);if(!settingsDpi)settingsDpi=96;settingsFontRefresh();auto*r=(RECT*)l;layoutSettings(r->left,r->top,false);return 0;}
 if(m==0x14)return 1;if(m==0xf){PAINT p{};HDC dc=BeginPaint(h,&p);FillRect(dc,&p.rcPaint,white);for(int id:settingsRows)if(flatEdit(id)&&sc(id)){RECT r=settingsEditFrame(sc(id));rounded(dc,r,spx(5),fieldFill,highContrastTheme&&GetFocus()==sc(id)?accent:frame);}EndPaint(h,&p);return 0;}if(m>=0x133&&m<=0x138){HDC dc=(HDC)w;HWND child=(HWND)l;bool field=m==0x133||m==0x134||m==0x135;SetTextColor(dc,(child==sc(ADMINHELP)||child==sc(ADMINSTATUS)||child==sc(UPDATEVERSIONS))?muted:ink);SetBkColor(dc,field?fieldFill:appFill);return (LR)(field?fieldBrush:white);}
 if(m==0x2c){auto*d=(MEASUREITEM*)l;if(d->type==3){d->height=spx(21);return 1;}}if(m==0x2b){auto*d=(DRAWITEM*)l;if(d->id<164){SettingsPaintScope scope(d->id);if(d->type==4){paintButton(d);return 1;}if(d->type==3){paintRow(d);return 1;}}}
 if(m==0x111){int id=LO(w),code=HI(w);if(flatCombo(id)&&sc(id)&&(code==1||code==3||code==4||code==7||code==8||code==9||code==10)){if(code==7)installComboPopup(sc(id));InvalidateRect(sc(id),nullptr,0);}
 if(flatEdit(id)&&(code==0x100||code==0x200||code==0x300)){
  RECT changed=settingsEditFrames[id];InvalidateRect(h,&changed,0);
  if(settingsLoading||settingsBusy||exiting)return 0;
  if(code==0x300){if(id==TRAILCOLOR)draftTrailAuto=false;if(!SetTimer(h,73,300,nullptr))autoSaveSettings();}
  else if(code==0x200){KillTimer(h,73);autoSaveSettings();restoreInvalidSetting(id);}
  return 0;
 }
 if(settingsLoading||settingsBusy||exiting)return 0;
 if(flatCombo(id)&&(code==8||(code==1&&!SendMessageW(sc(id),0x157,0,0)))){autoSaveSettings();return 0;}
 if(code!=0)return 0;
 if(popup||record||!IsWindowEnabled(mainwnd)){if(id==ADMINBOX)scheck(ADMINBOX,cfg.adminWindows);return 0;}
 if(id==TRAILRESET){refreshTrailAccent();showAutoTrailColor();autoSaveSettings();return 0;}
 if(flatCheck(id)){autoSaveSettings(id==ADMINBOX||id==STARTWINBOX);return 0;}
 if(id==UPDATEBTN){startUpdate(true);return 0;}
 if(id==CAPTUREBTN){SettingsTransaction guard;captureLogCommand();return 0;}
 if(id==TRAILPICK){SettingsTransaction guard;chooseTrailColor();saveSettingsForm();return 0;}
 if(id==IMPORTBTN||id==EXPORTBTN){SettingsTransaction guard;settingsFile(id==EXPORTBTN);return 0;}
 }

 return DefWindowProcW(h,m,w,l);}
static void openSettingsView(){if(exiting||popup||record)return;if(settingsWnd){if(IsIconic(settingsWnd))ShowWindow(settingsWnd,9);else ShowWindow(settingsWnd,5);SetForegroundWindow(settingsWnd);return;}ensureUI();labels();POINT center{};if(IsWindowVisible(mainwnd)&&!IsIconic(mainwnd)){RECT r{};GetWindowRect(mainwnd,&r);center={r.left+(r.right-r.left)/2,r.top+(r.bottom-r.top)/2};}else GetCursorPos(&center);bool restore=cfg.settingsPositionSaved!=0;if(restore)center={cfg.settingsX,cfg.settingsY};WC wc{};wc.cbSize=sizeof(wc);wc.hInstance=inst;wc.lpfnWndProc=settingsProc;wc.hCursor=LoadCursorW(nullptr,(const W*)PTR(32512));wc.hIcon=appicon;wc.hIconSm=appicon;wc.lpszClassName=L"miniGesturesSettings";RegisterClassExW(&wc);settingsWnd=CreateWindowExW(settingsExStyle,wc.lpszClassName,et(GENERAL_TAB),settingsStyle,center.x,center.y,spx(200),spx(100),nullptr,nullptr,inst,nullptr);if(!settingsWnd)return;settingsDpi=GetDpiForWindow(settingsWnd);if(!settingsDpi)settingsDpi=96;if(!createSettingsControls()){DestroyWindow(settingsWnd);return;}loadSettingsForm();updateSettingsTheme();layoutSettings(center.x,center.y,!restore);hideNativeFocus(settingsWnd);if(cfg.alwaysOnTop)SetWindowPos(settingsWnd,PTR(-1),0,0,0,0,1|2|16);ShowWindow(settingsWnd,5);rememberSettingsPosition();SetForegroundWindow(settingsWnd);SetFocus(sc(LANGBOX));}
static void closeSettingsView(){if(settingsWnd)DestroyWindow(settingsWnd);}
