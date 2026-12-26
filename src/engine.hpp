#pragma once
#include "actions.hpp"
#include "capture_log.hpp"
#include "remote_input.hpp"
// Hook thread owns capture state. A separate worker owns recognition/actions.
// controllerwnd is stable until process shutdown; mainwnd is UI-thread only.
static HWND mainwnd,overlaywnd; static DWORD hooktid,worktid,actiontid;static HANDLE hookthread,workerthread,actionthread,hookready,workready,actionready;static H mousehook,keyhook,diagkeyhook;static Snapshot* live;static volatile long running=1,hookok=0;static constexpr UINT MSG_CONFIG=0x8001,MSG_JOB=0x8002,MSG_RESULT=0x8003,MSG_TRAIL=0x8004,MSG_CLEAR=0x8005,MSG_EXECUTE=0x8006,MSG_RECORD=0x8007,MSG_GESTURE_TIMEOUT=0x8012;static volatile long recording=0,shapeRecording=0,trayMenuActive=0;
static H engineStop,metadataWake;static HANDLE metathread;static DWORD metatid;
static volatile long rulesActive=0,metadataPending=0,pendingJobs=0,actionStarted=0;
static constexpr UINT MSG_METADATA=0x8008,MSG_ENGINE_READY=0x800a,MSG_REFRESH_HOOKS=0x800b;
static constexpr UINT MSG_SHAPE_SESSION=0x8015,MSG_SHAPE_POINT=0x8016;
// UI publishes a session on the hook queue; the stroke and button ownership
// remain hook-thread-only. Point messages contain no allocated pointers.
static HWND shapeHookWindow=nullptr,externalShapeWindow=nullptr;
static long shapeHookSession=0,externalShapeSession=0;
static int externalShapeButton=0;

static P externalShapeLast{};
static inline bool postShapePoint(HWND window,long session,unsigned kind,POINT p){
 return PostMessageW(window,MSG_SHAPE_POINT,((WP)session<<2)|kind,
   (LP)((u64)(u32)p.x|((u64)(u32)p.y<<32)))!=0;
}
static constexpr int MAX_PENDING_JOBS=64;static constexpr UINT MSG_REARM=0x800c;static volatile long mouseEvents=0,mouseExpected=0,keyboardExpected=0;
// A single coalesced metadata update from a separate thread. The hook only reads its own copy.
struct MetadataPair {Target cursor,foreground;DWORD tick;};
struct CachedTarget{Target t;DWORD tick;};static constexpr int META_CACHE=32;static CachedTarget metadata[META_CACHE]{};static int metaNext=0;static DWORD ownPid;static W ownExecutable[520]{};static DWORD lastTrailTick;
// Hook-owned copy of process metadata proactively collected by the worker.
struct ProcessPath{DWORD pid,tick;int safety;W path[520];};
static constexpr int WARM_LIMIT=96;static constexpr UINT MSG_WARM_METADATA=0x800e;
struct WarmMetadata{int count;ProcessPath p[WARM_LIMIT];};
static WarmMetadata warm{};static volatile long warmPending=0;
static const ProcessPath* warmProcess(DWORD pid,DWORD now){for(int i=0;i<warm.count;i++)if(warm.p[i].pid==pid&&now-warm.p[i].tick<=20000)return &warm.p[i];return nullptr;}
static void acceptWarmMetadata(WarmMetadata* data){warm.count=data->count;memcpy(warm.p,data->p,sizeof(ProcessPath)*warm.count);freep(data);InterlockedExchange(&warmPending,0);}

static bool shouldStop(){return !running||WaitForSingleObject(engineStop,0)==0;}
static int waitMessage(MSG& m){if(shouldStop())return 0;int result=GetMessageW(&m,nullptr,0,0);return result>0;}
static Target identity(HWND h){Target t{};if(!h)return t;t.child=h;t.hwnd=GetAncestor(h,2);if(!t.hwnd)t.hwnd=h;GetWindowThreadProcessId(t.hwnd,&t.pid);return t;}
#include "task_view_win.hpp"
// The taskbar option covers the entire taskbar, including its icons.
 // Actual popup menus and notification overflow remain native.
static bool shellTrayClick(HWND h,bool taskbarGestures,POINT){
 if(!h)return false;HWND root=GetAncestor(h,2);W name[96]{};
 if(!GetClassNameW(root?root:h,name,96))return false;
 return (!taskbarGestures&&(eq(name,L"Shell_TrayWnd")||eq(name,L"Shell_SecondaryTrayWnd")))||
  eq(name,L"#32768")||eq(name,L"NotifyIconOverflowWindow")||eq(name,L"TopLevelWindowForOverflowXamlIsland");
}
// Fullscreen detection is opt-in and only runs when starting a candidate gesture.
// Compare the hovered top-level window with its monitor, not the taskbar work area.
// Framed windows (including maximized windows with an auto-hidden taskbar) and
// desktop surfaces are not fullscreen applications. No process queries or waits.
static bool fullscreenTarget(HWND h){
 if(!h)return false;HWND root=GetAncestor(h,2);if(root)h=root;
 if(!IsWindowVisible(h)||IsIconic(h))return false;
 const auto style=(u32)GetWindowLongPtrW(h,-16);
 if((style&0x00c00000u)==0x00c00000u||(IsZoomed(h)&&(style&0x00040000u)))return false;
 W cls[96]{};if(!GetClassNameW(h,cls,96))return false;
 if(eq(cls,L"Progman")||eq(cls,L"WorkerW")||eq(cls,L"Shell_TrayWnd")||eq(cls,L"Shell_SecondaryTrayWnd")||eq(cls,L"#32768")||eq(cls,L"NotifyIconOverflowWindow")||eq(cls,L"TopLevelWindowForOverflowXamlIsland"))return false;
 RECT r{};MONITOR mi{sizeof(mi)};H monitor=MonitorFromWindow(h,0);
 if(!monitor||!GetWindowRect(h,&r)||!GetMonitorInfoW(monitor,&mi))return false;
 const auto& m=mi.rcMonitor;
 return r.right>r.left&&r.bottom>r.top&&m.right>m.left&&m.bottom>m.top&&r.left<=m.left&&r.top<=m.top&&r.right>=m.right&&r.bottom>=m.bottom;
}
// Warm metadata runs on the metadata thread. A cold candidate may query limited
// process/token information directly, never wait for the periodic refresh.
#ifdef _WIN32
static int processIntegrity(H p){
 using OpenToken=B(*)(H,DWORD,H*);using TokenInfo=B(*)(H,int,void*,DWORD,DWORD*);
 static H adv=LoadLibraryExW(L"advapi32.dll",nullptr,0x800);
 static auto open=adv?(OpenToken)GetProcAddress(adv,"OpenProcessToken"):nullptr;static auto info=adv?(TokenInfo)GetProcAddress(adv,"GetTokenInformation"):nullptr;if(!open||!info)return -1;
 H token=nullptr;if(!p)return -1;
 int level=-1;alignas(8) u8 buf[256]{};DWORD n=0;
 if(open(p,8,&token)){if(info(token,25,buf,sizeof(buf),&n)&&n>=16){const u8* sid=*(const u8**)buf;up start=(up)buf,end=start+minn(n,sizeof(buf));if((up)sid>=start&&(up)sid+8<=end&&sid[1]&&sid[1]<=15&&(up)sid+8+4*sid[1]<=end){u32 v=0;memcpy(&v,sid+8+4*(sid[1]-1),4);level=(int)v;}}CloseHandle(token);}return level;
}
static int integrityLevel(DWORD pid){H p=OpenProcess(0x1000,0,pid);if(!p)return -1;int level=processIntegrity(p);CloseHandle(p);return level;}
#else
static int integrityLevel(DWORD){return 0x2000;}
#endif
static int ownIntegrity=-1;
// Small hook-owned cache for newly encountered processes; independent of the
// periodic warm scan and exact HWND cache. No allocations, waits or messages to
// a foreign window. Cache failures briefly, so inaccessible processes fail open.
static ProcessPath coldPaths[16]{};static bool coldPathQueried[16]{};static int coldNext=0;
static const ProcessPath* coldProcess(DWORD pid,bool needPath){
 DWORD now=GetTickCount();for(int i=0;i<16;i++){auto& c=coldPaths[i];if(c.pid==pid&&now-c.tick<=(c.safety==1&&(!needPath||*c.path)?15000u:100u)&&(!needPath||coldPathQueried[i]||c.safety!=1))return &c;}
 auto& c=coldPaths[coldNext];coldPathQueried[coldNext]=needPath;coldNext=(coldNext+1)%16;c={};c.pid=pid;c.tick=now;
#ifdef _WIN32
 int level=integrityLevel(pid);c.safety=ownIntegrity>=0&&level>=0&&level<=ownIntegrity?1:2;
 if(c.safety==1&&needPath){H p=OpenProcess(0x1000,0,pid);if(p){DWORD n=520;if(!QueryFullProcessImageNameW(p,0,c.path,&n))c.path[0]=0;CloseHandle(p);}}
#else
 ++fakeColdQueries;c.safety=fakeColdSafety;if(fakeColdPath&&needPath)cp(c.path,fakeColdPath,520);
#endif
 return &c;
}
static bool clickTargetSafe(const Target&t,bool cachedOnly=false){if(t.pid==ownPid)return true;if(t.inputSafety)return t.inputSafety==1;
 DWORD now=GetTickCount();
#ifdef _WIN32
 for(auto& v:metadata)if(v.t.pid==t.pid&&now-v.tick<=5000&&v.t.inputSafety)return v.t.inputSafety==1;
#endif
 if(auto*p=warmProcess(t.pid,now))return p->safety==1;
#ifndef _WIN32
 if(!fakeColdEnabled)return fakeInputSafe;
#endif
 // Already-known safety remains available even between warm scans.
 for(auto& p:coldPaths)if(p.pid==t.pid&&now-p.tick<=15000u&&p.safety)return p.safety==1;
 if(cachedOnly){if(metadataWake)SetEvent(metadataWake);return false;}
 auto*p=coldProcess(t.pid,false);if(metadataWake)SetEvent(metadataWake);return p->safety==1;
}
static bool isOwnEditorFrame(HWND h){W cls[64]{};return h&&GetClassNameW(h,cls,64)&&(eq(cls,L"miniGesturesMain")||(eq(cls,L"miniGesturesController")&&IsWindowVisible(h)));}
static bool targetForHook(HWND h,Target& out,bool& deferred,const Snapshot* snap=nullptr,bool fastOnly=false){if(!snap)snap=live;deferred=false;out=identity(h);if(out.hwnd==overlaywnd&&overlaywnd)return false;if(!out.hwnd||!out.pid)return false;
 // All interactive miniGestures windows, including modal editors and
 // system dialogs, participate in the same gesture routing as other apps.
 // Never target a disabled owner, an invisible controller, or a recording
 // surface while the user is explicitly teaching a gesture or shortcut.
 if(out.pid==ownPid){
  if(recording||shapeRecording||!IsWindowEnabled(out.hwnd)||!IsWindowVisible(out.hwnd))return false;
  W cls[128]{};if(!GetClassNameW(out.hwnd,cls,128))return false;
  if(eq(cls,L"miniGesturesTrail")||eq(cls,L"tooltips_class32"))return false;
#ifdef _WIN32
  // A ComboLBox is an implementation detail of its owning dialog, not
  // an independent application window. Window gestures must not destroy
  // or move the native dropdown itself.
  if(eq(cls,L"ComboLBox")){
   HWND owner=GetWindow(out.hwnd,4); // GW_OWNER
   Target parent=identity(owner);
   if(parent.hwnd&&parent.pid==ownPid&&parent.hwnd!=out.hwnd&&IsWindowEnabled(parent.hwnd)&&IsWindowVisible(parent.hwnd)){
    out=parent;if(!GetClassNameW(out.hwnd,cls,128))return false;
   }else return false;
  }
#endif
  if(!snap->rules)return true;
  // Never send WM_GETTEXT synchronously to our UI from the input hook:
  // a modal dialog can be waiting for this same mouse message.
  cp(out.exe,ownExecutable,520);cp(out.cls,cls,128);out.inputSafety=1;
  DWORD now=GetTickCount();bool haveTitle=false;
  if(eq(cls,L"miniGesturesMain")){cp(out.title,L"miniGestures",256);haveTitle=true;}
  else for(auto& c:metadata)if(c.t.hwnd==out.hwnd&&c.t.pid==ownPid&&now-c.tick<=30000){
   cp(out.title,c.t.title,256);haveTitle=true;break;
  }
  if(snap->pathRules&&!*out.exe){
   if(metadataWake)SetEvent(metadataWake);
   if(snap->exclusionRules)return false;deferred=true;return true;
  }
  if(!haveTitle){
   // Preserve potentially matching title exclusions until the metadata
   // thread has seen this window. Unrelated exclusions do not block it.
   for(int i=0;i<snap->c.ne;i++){auto& r=snap->c.e[i];
    if(r.enabled&&*r.title&&executableMatchesRule(r,out.exe)&&matchfield(out.cls,r.cls)){
     if(metadataWake)SetEvent(metadataWake);return false;
    }
   }
   for(int i=0;i<snap->c.na;i++){auto& r=snap->c.a[i];
    if(r.enabled&&*r.title&&executableMatchesRule(r,out.exe)&&matchfield(out.cls,r.cls)){deferred=true;break;}
   }
   if(metadataWake)SetEvent(metadataWake);
  }
  return true;
 }
 if(!snap->rules)return true;
 DWORD now=GetTickCount();
 for(auto& c:metadata)if(c.t.hwnd==out.hwnd&&c.t.pid==out.pid&&now-c.tick<=15000){HWND child=out.child;out=c.t;out.child=child;if(!snap->pathRules||*out.exe){if(out.pid!=ownPid&&(!fastOnly||snap->exclusionRules)){GetClassNameW(out.hwnd,out.cls,128);out.title[0]=0;GetWindowTextW(out.hwnd,out.title,256);}return true;}break;}
 if(out.pid!=ownPid){const W* path=nullptr;int safety=0;
  for(auto& c:metadata)if(c.t.pid==out.pid&&now-c.tick<=20000&&(!snap->pathRules||*c.t.exe)){path=c.t.exe;safety=c.t.inputSafety;break;}
  if(!path)if(auto*p=warmProcess(out.pid,now)){path=p->path;safety=p->safety;}
  // The first gesture on a different desktop need not wait for the background
  // scanner. Only query an uncached candidate, not every mouse movement.
#ifdef _WIN32
  if(!path||(snap->pathRules&&!*path)){
#else
  if(fakeColdEnabled&&(!path||(snap->pathRules&&!*path))){
#endif
   if(!fastOnly){auto*p=coldProcess(out.pid,snap->pathRules);path=p->path;safety=p->safety;}
  }
  // Class/title are read from the actual hovered HWND, not the last foreground.
  if(path&&(!snap->pathRules||*path)&&GetClassNameW(out.hwnd,out.cls,128)){cp(out.exe,path,520);out.inputSafety=safety;out.title[0]=0;GetWindowTextW(out.hwnd,out.title,256);return true;}
 }
 // If identity cannot be verified, preserve exclusions and native click delivery.
 if(metadataWake)SetEvent(metadataWake);if(snap->exclusionRules)return false;deferred=true;return true;}
static void cacheTarget(const Target&t,DWORD tick){if(!t.hwnd||!t.pid)return;for(auto& c:metadata)if(c.t.hwnd==t.hwnd&&c.t.pid==t.pid){c.t=t;c.tick=tick;return;}metadata[metaNext]={t,tick};metaNext=(metaNext+1)%META_CACHE;}
// Warm scans need only process identity, not every window title/class. Keep the
// same freshness interval and refresh the exact hovered/foreground metadata.
static ProcessPath* metadataProcess(DWORD pid,ProcessPath* paths,int& next){DWORD now=GetTickCount();ProcessPath* found=nullptr;for(int i=0;i<WARM_LIMIT;i++)if(paths[i].pid==pid&&now-paths[i].tick<15000){found=&paths[i];break;}if(!found){found=&paths[next];next=(next+1)%WARM_LIMIT;found->pid=pid;found->tick=now;found->path[0]=0;H p=OpenProcess(0x1000,0,pid);
#ifdef _WIN32
 int level=processIntegrity(p);
#else
 int level=integrityLevel(pid);
#endif
 found->safety=(ownIntegrity>=0&&level>=0&&level<=ownIntegrity)?1:2;if(p){DWORD n=520;QueryFullProcessImageNameW(p,0,found->path,&n);CloseHandle(p);}}return found;}
static Target metadataTargetIdentity(Target t,ProcessPath* paths,int& next){if(!t.hwnd||!t.pid)return t;auto* found=metadataProcess(t.pid,paths,next);t.inputSafety=found->safety;cp(t.exe,found->path,520);GetClassNameW(t.hwnd,t.cls,128);GetWindowTextW(t.hwnd,t.title,256);return t;}
static Target metadataTarget(HWND hwnd,ProcessPath* paths,int& next){return metadataTargetIdentity(identity(hwnd),paths,next);}
static bool sameTarget(const Target&a,const Target&b){return a.hwnd==b.hwnd&&a.pid==b.pid&&a.inputSafety==b.inputSafety&&eq(a.exe,b.exe)&&eq(a.cls,b.cls)&&eq(a.title,b.title);}
struct WarmScan{WarmMetadata* data;ProcessPath* paths;int* next;};
static void warmWindow(WarmScan& scan,HWND hwnd){
 if(!hwnd||scan.data->count>=WARM_LIMIT)return;auto t=identity(hwnd);if(!t.pid)return;
 for(int i=0;i<scan.data->count;i++)if(scan.data->p[i].pid==t.pid)return;
 auto* cached=metadataProcess(t.pid,scan.paths,*scan.next);scan.data->p[scan.data->count++]=*cached;
}
#ifdef _WIN32
static B CB warmEnum(HWND hwnd,LP arg){auto& scan=*(WarmScan*)arg;if(shouldStop()||scan.data->count>=WARM_LIMIT)return 0;if(IsWindowVisible(hwnd))warmWindow(scan,hwnd);return 1;}
static void publishWarm(ProcessPath* paths,int& next){
 if(warmPending)return;auto*d=(WarmMetadata*)allocRaw(sizeof(WarmMetadata));if(!d)return;d->count=0;
 WarmScan scan{d,paths,&next};H user=GetModuleHandleW(L"user32.dll");
 using ShellWindow=HWND(CB*)();using Enum=B(CB*)(B(CB*)(HWND,LP),LP);
 static auto shell=(ShellWindow)GetProcAddress(user,"GetShellWindow");static auto enumerate=(Enum)GetProcAddress(user,"EnumWindows");
 // Prioritize the Explorer desktop, regardless of foreground focus.
 if(shell)warmWindow(scan,shell());POINT p{};if(GetCursorPos(&p))warmWindow(scan,WindowFromPoint(p));warmWindow(scan,GetForegroundWindow());
 if(enumerate)enumerate(warmEnum,(LP)&scan);
 if(!shouldStop()&&!InterlockedExchange(&warmPending,1)){if(PostThreadMessageW(hooktid,MSG_WARM_METADATA,0,(LP)d))return;InterlockedExchange(&warmPending,0);}freep(d);
}
#endif
#ifdef _WIN32
static bool userIdleForMetadata(DWORD thresholdMs){
 struct LastInput{UINT cbSize;DWORD dwTime;};
 using Fn=B(CB*)(LastInput*);
 static auto getLast=(Fn)GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetLastInputInfo");
 if(!getLast)return false;
 LastInput li{sizeof(li),0};
 return getLast(&li)!=0&&(GetTickCount()-li.dwTime)>=thresholdMs;
}
static void CB metaWinEventProc(H,DWORD,HWND,i32,i32,DWORD,DWORD){
 if(metadataWake)SetEvent(metadataWake);
}
#endif
static DWORD CB metamain(void*){
 static ProcessPath paths[WARM_LIMIT]{};int next=0;MetadataPair previous{};H events[]={engineStop,metadataWake};DWORD lastWarm=0;bool warmed=false;
#ifdef _WIN32
 MSG msg{};PeekMessageW(&msg,nullptr,0,0,0);
 using SetEventHook=H(CB*)(DWORD,DWORD,H,void(CB*)(H,DWORD,HWND,i32,i32,DWORD,DWORD),DWORD,DWORD,DWORD);
 using UnhookEvent=B(CB*)(H);
 H u32dll=GetModuleHandleW(L"user32.dll");
 auto setWinEvent=(SetEventHook)GetProcAddress(u32dll,"SetWinEventHook");
 auto unhookWinEvent=(UnhookEvent)GetProcAddress(u32dll,"UnhookWinEvent");
 // Wake immediately on foreground switches so idle can sleep INFINITE (0 wakeups/s).
 H fgEventHook=setWinEvent?setWinEvent(3,3,nullptr,metaWinEventProc,0,0,0):nullptr;
#endif
 while(!shouldStop()){
#ifdef _WIN32
  while(PeekMessageW(&msg,nullptr,0,0,1)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  const bool diag=mgdiag::enabled();
  // Poll only while explicitly capturing diagnostics; independent of metadata rules.
  if(diag){POINT p{};GetCursorPos(&p);Target hovered=identity(WindowFromPoint(p));diagnosticState("sample hover child pid tid fg active focus capture",hovered);MG_LOG("sample engine running mouseExpected keyboardExpected pendingJobs hookOK",running,mouseExpected,keyboardExpected,pendingJobs,hookok);}
  const bool idle=!diag&&warmed&&userIdleForMetadata(1500);
#else
  const bool diag=false,idle=false;
#endif
  if(!idle&&(rulesActive||mouseExpected)&&!metadataPending){POINT p{};GetCursorPos(&p);MetadataPair current{};
   current.cursor=metadataTarget(WindowFromPoint(p),paths,next);auto fg=identity(GetForegroundWindow());fg.child=fg.hwnd;current.foreground=fg.hwnd==current.cursor.hwnd&&fg.pid==current.cursor.pid?current.cursor:metadataTargetIdentity(fg,paths,next);current.tick=GetTickCount();
   if(current.tick-previous.tick>=10000||!sameTarget(current.cursor,previous.cursor)||!sameTarget(current.foreground,previous.foreground)){auto*d=(MetadataPair*)allocRaw(sizeof(MetadataPair));if(d){*d=current;if(!shouldStop()&&!InterlockedExchange(&metadataPending,1)){if(PostThreadMessageW(hooktid,MSG_METADATA,0,(LP)d))previous=current;else{InterlockedExchange(&metadataPending,0);freep(d);}}else freep(d);}}}
#ifdef _WIN32
  DWORD now=GetTickCount();if(!idle&&(rulesActive||mouseExpected)&&(!warmed||now-lastWarm>=3000)&&!warmPending){publishWarm(paths,next);lastWarm=now;warmed=true;}
  DWORD waitMs=(rulesActive||mouseExpected||diag)?(idle?(fgEventHook?0xffffffffu:1000u):150u):0xffffffffu;
  DWORD r=MsgWaitForMultipleObjectsEx(2,events,waitMs,0x4ff,0);
  if(r==0||r==0xffffffff)break;
#else
  DWORD waitMs=(rulesActive||mouseExpected)?150u:0xffffffffu;
  DWORD r=WaitForMultipleObjects(2,events,0,waitMs);if(r==0||r==0xffffffff)break;
#endif
 }
#ifdef _WIN32
 if(fgEventHook&&unhookWinEvent)unhookWinEvent(fgEventHook);
#endif
 return 0;
}
// Preserve event ordering: the replay message is consumed by the hook's
// message loop only after the physical release callback has returned.
// Posting directly to an independently scheduled worker can race that
// release. Never call SendInput from WH_MOUSE_LL itself.
static constexpr UINT MSG_REPLAY_CLICK=0x800d,MSG_RELAY_JOB=0x800f;
static mgremote::ReplayGuard replayGuard;
static bool replay(int button){
 if(button<1||button>5||!running||!hooktid||replayGuard.active)return false;
 DWORD tick=GetTickCount();
 MG_LOG("click replay queued button enqueueTick",button,tick);
 return PostThreadMessageW(hooktid,MSG_REPLAY_CLICK,(WP)button,(LP)tick)!=0;
}
static void replayQueuedClick(WP button,LP tick){
 if(!running||button<1||button>5)return;
 DWORD before=GetTickCount();
 MG_LOG("click replay dispatch button queueMs",button,before-(DWORD)tick);
 POINT p{};bool known=GetCursorPos(&p)!=0;
 replayGuard.begin((int)button,p.x,p.y,known);
 bool ok=click((int)button);
#ifdef _WIN32
 DWORD error=ok?0:GetLastError();
#else
 DWORD error=0;
#endif
 replayGuard.end(GetTickCount(),ok);
 MG_LOG("click replay completion button success injectionMs error",button,ok,GetTickCount()-before,error);
}

#include "gesture_match.hpp"
struct Capture{Snapshot*s;Target t;int button,mods,n,used,moved,swallow,mask,deferred;DWORD started;bool expired;P p[maxDrawingPoints];};static Capture cap;static up captureTimer=0;static int blocked=0;static unsigned injectedBlocked=0;
static inline bool cantrigger(const Config&c,const Target&t,int b,int m,int trig){int pr=profile(c,t);for(int i=0;i<c.ng;i++)if(eligible(c,c.g[i],t,pr,b,m,trig)&&(trig||c.g[i].count))return true;return false;}
static inline void finishJob(Job*j){release(j->s);freep(j);InterlockedExchangeAdd(&pendingJobs,-1);}
static inline bool postjob(Job*j,bool fromHook=false){if(!j)return false;MG_LOG("queue job target child pid trigger samples deferred hook",(up)j,(up)j->t.hwnd,(up)j->t.child,j->t.pid,j->trigger,j->n,j->deferred,fromHook);if(InterlockedIncrement(&pendingJobs)>MAX_PENDING_JOBS||!running||!PostThreadMessageW(fromHook?hooktid:worktid,fromHook?MSG_RELAY_JOB:MSG_JOB,0,(LP)j)){MG_LOG("queue rejected job",(up)j);finishJob(j);return false;}return true;}
// Do not race the consumed physical mouse/key edge with activation on another
// worker. This relay runs in the hook message loop after its callback returns.
static void relayJob(Job*j){MG_LOG("relay job",(up)j);if(!running||!PostThreadMessageW(worktid,MSG_JOB,0,(LP)j)){MG_LOG("relay rejected job",(up)j);finishJob(j);}}
static inline bool submit(int trig,const Target* current=nullptr,bool deferred=false){Job*j=allocateJob(trig?0:cap.n);if(!j)return false;j->s=cap.s;retain(j->s);j->t=current?*current:cap.t;j->button=cap.button;j->mods=cap.mods;j->trigger=trig;j->deferred=current?deferred:cap.deferred;j->n=cap.n;if(!trig)memcpy(j->p,cap.p,cap.n*sizeof(P));return postjob(j,true);}
static inline void stopCaptureTimer(){if(captureTimer){KillTimer(nullptr,captureTimer);captureTimer=0;}}
static inline void expireCapture(DWORD now){
 if(!cap.s||cap.used||cap.expired||!(cap.mask&1)||!gestureTimeoutExpired(cap.started,now,cap.s->c.gestureTimeoutMs))return;
 cap.expired=true;stopCaptureTimer();
 if(cap.moved&&cap.s->c.overlay)PostMessageW(controllerwnd,MSG_CLEAR,0,0);
 MG_LOG("drawn gesture timeout ms",now-cap.started);
}
static constexpr UINT MSG_RELEASE_SNAPSHOT=0x8014;
// Old snapshots can own many allocations. Transfer their last hook-owned
// reference to the worker, never wait on it in an input callback.
static void releaseLater(Snapshot* s){if(s&&(!running||!worktid||!PostThreadMessageW(worktid,MSG_RELEASE_SNAPSHOT,0,(LP)s)))release(s);}
static inline void resetcap(){stopCaptureTimer();cap.expired=false;bool clearTrail=cap.moved&&cap.s&&cap.s->c.overlay;if(cap.s){if(cap.s==live)release(cap.s);else releaseLater(cap.s);}cap.s=nullptr;cap.button=0;cap.n=0;cap.used=0;cap.moved=0;cap.swallow=0;if(running&&clearTrail)PostMessageW(controllerwnd,MSG_CLEAR,0,0);}
static inline int mb(UINT msg,DWORD data){switch(msg){case 0x201:case 0x202:return 1;case 0x204:case 0x205:return 2;case 0x207:case 0x208:return 3;case 0x20b:case 0x20c:return HI(data)==1?4:5;}return 0;}
static inline bool isdown(UINT m){return m==0x201||m==0x204||m==0x207||m==0x20b;}
static inline bool isup(UINT m){return m==0x202||m==0x205||m==0x208||m==0x20c;}
// The immutable snapshot contains the complete trigger bitmask for each button
// and modifier combination. The common global-only path never scans gestures.
static int captureMask(const Snapshot& snap,const Target&t,bool deferred,int b,int mod){
 const auto&c=snap.c;if(!snap.rules||deferred)return snap.buttons[b][mod];
 int pr=profile(c,t),mask=0;bool inherited=inherits(c,pr);unsigned types=((snap.buttons[b][mod]&0x1e)?1u<<4:0)|((snap.buttons[b][mod]&0xe0)?1u<<3:0);unsigned exclusions=exclusionMask(c,t,types);bool wheelExcluded=(exclusions&(1u<<4))!=0,rockerExcluded=(exclusions&(1u<<3))!=0;
 BindingRange range(snap,b,mod);for(int i=range.first;range.valid(i);i=range.advance(i)){const auto&g=c.g[i];if(!g.enabled||!g.steps||!(g.profile==pr||(g.profile==0&&inherited&&!blockedGlobal(c,pr,g.id)))||activationButton(c,g)!=b||g.mods!=mod||g.trigger>=8||(!g.trigger&&!g.count))continue;if((g.trigger>=1&&g.trigger<=4&&wheelExcluded)||(g.trigger>=5&&rockerExcluded))continue;mask|=1<<g.trigger;if(mask==snap.buttons[b][mod])break;}return mask;
}
// Wheel and rocker triggers are discrete events. While the activation button
// remains held across desktop switches, resolve each trigger at its own point.
// Drawn shapes re-resolve at their original press coordinate on recognition,
// so a window that restores during the stroke is picked up without redirecting
// ordinary strokes that cross into another window.
static bool submitAtPointer(int trig,POINT point){
 if(!(cap.s->buttons[cap.button][cap.mods]&(1<<trig)))return false;
 HWND h=gestureWindowAt(point);Target t{};bool deferred=false;const auto& c=cap.s->c;MG_LOG("submit rehit trigger original hit",trig,(up)cap.t.hwnd,(up)h);
 if(shellTrayClick(h,c.taskbarGestures,point)||(c.disableFullscreenGestures&&fullscreenTarget(h))||!targetForHook(h,t,deferred,cap.s)||(!deferred&&cap.s->rules&&excluded(c,t,1)))return false;
 if(trig==0&&cap.button==1&&t.pid==ownPid&&isOwnEditorFrame(t.hwnd)){W cls[64]{};if(GetClassNameW(h,cls,64)&&eq(cls,L"miniGesturesCanvas"))return false;}
 if(!(captureMask(*cap.s,t,deferred,cap.button,cap.mods)&(1<<trig))||!clickTargetSafe(t))return false;
 t.x=point.x;t.y=point.y;t.hasPoint=1;return submit(trig,&t,deferred);
}
// When teaching a shape, capture a left/right stroke starting outside the
// editor or on its canvas. Non-canvas native controls remain native.
// Consume the matching release even if recording is cancelled mid-stroke.
static bool captureExternalShape(UINT msg,const MOUSEHOOK& m,int b){
 const long session=InterlockedExchangeAdd(&shapeRecording,0);
 const bool active=session&&session==shapeHookSession&&shapeHookWindow;
 if(externalShapeButton){
  const bool current=active&&session==externalShapeSession;
  if(msg==0x200&&current){
   P q{m.pt.x,m.pt.y};
   if(mgangular::reached(q,externalShapeLast,minSegmentPx)){
    if(postShapePoint(externalShapeWindow,externalShapeSession,1,m.pt))externalShapeLast=q;
   }
   return false; // Keep cursor motion native.
  }
  if(b==externalShapeButton&&isdown(msg))return true;
  if(msg==(externalShapeButton==1?0x202u:0x205u)){
   if(current)postShapePoint(externalShapeWindow,externalShapeSession,2,m.pt);
   MG_LOG("shape recording end button session",externalShapeButton,externalShapeSession);
   externalShapeButton=0;externalShapeWindow=nullptr;externalShapeSession=0;
   if(!session)PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);
   return true;
  }
  return false;
 }
 // Accept both physical button-down messages explicitly. The recorder is
 // modal for its lifetime, not dependent on the foreground window.
 if(!active||(msg!=0x201&&msg!=0x204))return false;
 b=msg==0x201?1:2;
 if(GetAsyncKeyState(b==1?2:1)&0x8000)return false;
 HWND hit=WindowFromPoint(m.pt);
 if(hit&&(hit==shapeHookWindow||GetAncestor(hit,2)==shapeHookWindow)){
  W cls[64]{};
  // Route the canvas through the same screen-coordinate recorder as
  // external strokes. Keep title bar and dialog controls native.
  if(!GetClassNameW(hit,cls,64)||!eq(cls,L"miniGesturesCanvas"))return false;
 }
 if(!postShapePoint(shapeHookWindow,session,0,m.pt))return false;
 externalShapeButton=b;externalShapeWindow=shapeHookWindow;
 externalShapeSession=session;externalShapeLast={m.pt.x,m.pt.y};
 MG_LOG("shape recording begin button session",b,session);
 return true;
}
static LR CB hookproc(int n,WP msg,LP lp){
 if(n<0||!running||!live)return CallNextHookEx(mousehook,n,msg,lp);
 InterlockedIncrement(&mouseEvents);auto&m=*(MOUSEHOOK*)lp;auto pass=[&](){return CallNextHookEx(mousehook,n,msg,lp);};
 if(msg!=0x200)MG_LOG("mouse edge message flags own buttonData capButton used moved blocked",msg,m.flags,m.extra==MARK,m.mouseData,cap.button,cap.used,cap.moved,blocked);
 int b=mb((UINT)msg,m.mouseData);
 // Own input must never enter the capture state machine, even if an input
 // bridge stripped the marker while transporting our replacement click.
 bool own=m.extra==MARK;
 if(own||replayGuard.active||(replayGuard.phase&&b&&!shapeRecording&&!externalShapeButton)){
  if(replayGuard.bypass(m.flags,own,b,isdown((UINT)msg),isup((UINT)msg),m.pt.x,m.pt.y,GetTickCount())){
   if(b)MG_LOG("replay input bypass message flags rawMarker active pending",msg,m.flags,m.extra,replayGuard.active,replayGuard.phase);
   return pass();
  }
 }
 // Preserve the active stroke's input policy until its matching release.
 // Also drain any already-consumed injected rocker release after a settings change.
 bool allowExternal=cap.s?cap.s->c.allowRemoteInput!=0:live->c.allowRemoteInput!=0;
 if(b&&isup((UINT)msg)&&(injectedBlocked&(1u<<b)))allowExternal=true;
 if(!mgremote::accepts(m.flags,own,allowExternal))return pass();
 if(b&&isup((UINT)msg)&&(blocked&(1<<b))){blocked&=~(1<<b);injectedBlocked&=~(1u<<b);if(!blocked&&!cap.button&&(!live->c.enabled||!live->mouseWanted))PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);return 1;}
 if(!cap.button&&(shapeRecording||externalShapeButton)){
  if(captureExternalShape((UINT)msg,m,b))return 1;
  if(externalShapeButton)return pass();
 }
 if(shapeRecording||!running||!live->c.enabled){if(cap.button&&b==cap.button&&isup((UINT)msg)){int old=cap.button;bool used=cap.used||(cap.moved&&(cap.mask&1)),exclusive=cap.swallow;resetcap();PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);if(exclusive&&(used||replay(old)))return 1;}return pass();}
 // A native tray menu is modal. Do not start a new capture while it is
 // being opened/tracked; already captured releases still drain normally.
 if(!cap.button&&trayMenuActive)return pass();
 if(!cap.button&&b&&isdown((UINT)msg)){
  bool possible=false;for(int i=0;i<16;i++)if(live->buttons[b][i]){possible=true;break;}if(!possible){MG_LOG("capture skipped no button binding",b);return pass();}int mod=mods(),mask=live->buttons[b][mod];if(!mask){MG_LOG("capture skipped no modifier binding button mods",b,mod);return pass();}
  // Reserve both edges only when the target is eligible and safe to replay.
  // Right clicks are common; do not enumerate the desktop or call DWM
  // until movement, a wheel event or a rocker confirms an actual gesture.
  const bool fastRight=b==2;
  DWORD captureBegin=mgdiag::enabled()?GetTickCount():0;
  HWND nativeHit=WindowFromPoint(m.pt);if(shellTrayClick(nativeHit,live->c.taskbarGestures,m.pt))return pass();
  HWND hovered=fastRight?nativeHit:gestureWindowAtHit(m.pt,nativeHit);Target t{};bool deferred=false;
  if((hovered!=nativeHit&&shellTrayClick(hovered,live->c.taskbarGestures,m.pt))||(live->c.disableFullscreenGestures&&fullscreenTarget(hovered))||!targetForHook(hovered,t,deferred,nullptr,fastRight)||(!deferred&&live->rules&&excluded(live->c,t,1))){MG_LOG("capture skipped target filter hovered target pid",(up)hovered,(up)t.hwnd,t.pid);return pass();}
  if(b==1&&t.pid==ownPid&&isOwnEditorFrame(t.hwnd)){W cls[64]{};if(GetClassNameW(hovered,cls,64)&&eq(cls,L"miniGesturesCanvas"))return pass();}mask=captureMask(*live,t,deferred,b,mod);if(!mask||!clickTargetSafe(t,fastRight&&live->rules)){MG_LOG("capture skipped mask or safety target pid mask",(up)t.hwnd,t.pid,mask);return pass();}
  cap.mask=mask;cap.deferred=deferred;lastTrailTick=0;cap.s=live;retain(cap.s);t.x=m.pt.x;t.y=m.pt.y;t.hasPoint=1;cap.t=t;cap.button=b;cap.mods=mod;cap.n=1;cap.p[0]={m.pt.x,m.pt.y};cap.used=cap.moved=0;cap.expired=false;cap.started=m.time;if((mask&1)&&cap.s->c.gestureTimeoutMs>0)captureTimer=SetTimer(nullptr,0,(UINT)cap.s->c.gestureTimeoutMs,nullptr);// A rocker-right-only left press stays native: no click replay or drag interference.
  cap.swallow=!(b==1&&mask==(1<<6));MG_LOG("capture press processing button elapsedMs fastPath",b,GetTickCount()-captureBegin,fastRight);MG_LOG("capture begin target child pid button mods mask swallow deferred",(up)t.hwnd,(up)t.child,t.pid,b,mod,mask,cap.swallow,deferred);return cap.swallow?1:pass();
 }
 if(!cap.button)return pass();if(b==cap.button&&isdown((UINT)msg))return cap.swallow?1:pass();const auto&c=cap.s->c;
 // Plain right-up: do not run timeout/recognition logic, allocate a job,
 // resolve the target again, or delay dispatch with a timer. Preserve the
 // threshold test even if the final movement did not produce WM_MOUSEMOVE.
 if(b==2&&cap.button==2&&isup((UINT)msg)&&!cap.used&&!cap.moved&&
    !mgangular::reached(P{m.pt.x,m.pt.y},cap.p[0],c.threshold)){
  bool exclusive=cap.swallow;resetcap();
  if(!live->mouseWanted)PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);
  if(exclusive&&replay(2))return 1;
  return pass();
 }
 expireCapture(m.time);
 if(msg==0x200&&!cap.used&&cap.expired){if(!cap.moved&&mgangular::reached(P{m.pt.x,m.pt.y},cap.p[0],c.threshold))cap.moved=1;}
 if(msg==0x200&&!cap.used&&!cap.expired){P q{m.pt.x,m.pt.y};if(appendDrawingPoint(cap.p,cap.n,q)){if(!cap.moved&&mgangular::reached(q,cap.p[0],c.threshold)){cap.moved=1;if((cap.mask&1)&&c.overlay){lastTrailTick=GetTickCount();for(int i=0;i<cap.n;i++)PostMessageW(controllerwnd,MSG_TRAIL,i==0?1:0,(LP)((u64)(u32)cap.p[i].x|((u64)(u32)cap.p[i].y<<32)));}}else if(cap.moved&&(cap.mask&1)&&c.overlay){DWORD now=GetTickCount();if(!lastTrailTick||now-lastTrailTick>=16){lastTrailTick=now;PostMessageW(controllerwnd,MSG_TRAIL,0,(LP)((u64)(u32)q.x|((u64)(u32)q.y<<32)));}}}}
 if((msg==0x20a||msg==0x20e)&&!cap.moved){int d=(short)HI(m.mouseData);int trig=msg==0x20a?(d>0?1:2):(d>0?4:3);if(submitAtPointer(trig,m.pt)){cap.used=1;return cap.swallow?1:pass();}}
 if(b&&b!=cap.button&&b<=3&&isdown((UINT)msg)&&!cap.moved){int trig=4+b;if(submitAtPointer(trig,m.pt)){cap.used=1;// Even with a native left press, consume both edges of the matched right click.
 if(cap.swallow||trig==6){blocked|=1<<b;if(m.flags&3u)injectedBlocked|=1u<<b;return 1;}return pass();}}
 if(b==cap.button&&isup((UINT)msg)){int old=b;bool used=cap.used,exclusive=cap.swallow;bool moved=cap.moved||mgangular::reached(P{m.pt.x,m.pt.y},cap.p[0],c.threshold);MG_LOG("capture release target child pid button used moved swallow points",(up)cap.t.hwnd,(up)cap.t.child,cap.t.pid,b,used,moved,exclusive,cap.n);if(!used&&moved&&(cap.mask&1)){if(cap.expired){PostMessageW(controllerwnd,MSG_GESTURE_TIMEOUT,0,0);used=true;}else{P q{m.pt.x,m.pt.y};appendDrawingPoint(cap.p,cap.n,q,true);bool submitted=submitAtPointer(0,{cap.p[0].x,cap.p[0].y});MG_LOG("shape submit result",submitted);used=true;}}resetcap();if(!live->mouseWanted)PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);if(exclusive&&(used||replay(old)))return 1;return pass();}
 return pass();
}
static int heldkeys[256];
static ScreenshotKeyPass screenshotKeys;
static OwnPrintScreen ownPrintScreen;
extern "C" int CB NativeScreenClipEnabled();
extern "C" int CB NativeQueueScreenClip();
static bool routeOwnPrintScreen(){
 DWORD pid=0;HWND fg=GetForegroundWindow();
 return fg&&GetWindowThreadProcessId(fg,&pid)&&pid==ownPid&&mods()==0&&NativeScreenClipEnabled();
}
static int actionRecordCandidate=0;
static int recordModifierMask(int vk){switch(vk){case 0x12:case 0xa4:case 0xa5:return 1;case 0x11:case 0xa2:case 0xa3:return 2;case 0x10:case 0xa0:case 0xa1:return 4;case 0x5b:case 0x5c:return 8;default:return 0;}}
static int capturedModifiers(){int mask=0;for(int i=0;i<256;i++)if(heldkeys[i]==2)mask|=recordModifierMask(i);return mask;}
// Passive observation of our own injected events only. Never log physical keys
// or scan codes for Unicode text; never consume an observed event.
static LR observeOwnKey(H hook,int n,WP msg,LP lp){
 if(n<0)return CallNextHookEx(hook,n,msg,lp);
 const auto&k=*(KEYHOOK*)lp;
 if(k.extra!=MARK||!mgdiag::enabled())return CallNextHookEx(hook,n,msg,lp);
 const DWORD vk=k.vkCode,flags=k.flags,scan=vk==0xe7?0:k.scanCode;
 const LR result=CallNextHookEx(hook,n,msg,lp);
 MG_LOG("own injected key edge message flags vk scan downstreamResult",msg,flags,vk,scan,(up)result);
 return result;
}
static LR CB diagnosticKeyboardProc(int n,WP msg,LP lp){return observeOwnKey(diagkeyhook,n,msg,lp);}
static LR CB keyboardproc(int n,WP msg,LP lp){if(n<0||!running)return CallNextHookEx(keyhook,n,msg,lp);auto&k=*(KEYHOOK*)lp;if(k.extra==MARK)return observeOwnKey(keyhook,n,msg,lp);if(k.vkCode>255)return CallNextHookEx(keyhook,n,msg,lp);int vk=k.vkCode;bool down=msg==0x100||msg==0x104;bool up=msg==0x101||msg==0x105;
 // Plain physical Print Screen on our own windows can fail in the Windows
 // shell, especially at elevated integrity. Route it to the normal-user
 // Snipping Tool instead. Never intercept other apps or modified variants.
 if(vk==0x2c&&!(k.flags&0x10)){
  bool route=ownPrintScreen.needsPolicy(down,up)&&!(k.flags&0x20)&&routeOwnPrintScreen();
  auto decision=ownPrintScreen.edge(down,up,route);heldkeys[vk]=0;
  if(decision==OwnPrintScreen::Consume)return 1;
  if(decision==OwnPrintScreen::Launch&&NativeQueueScreenClip())return 1;
  return CallNextHookEx(keyhook,n,msg,lp);
 }
 // Pass both edges to Windows before recording, target lookup or dispatch.
 if(screenshotKeys.pass(vk,down,up,vk=='S'?mods():0)){heldkeys[vk]=0;return CallNextHookEx(keyhook,n,msg,lp);}
 if(up&&heldkeys[vk]){int kind=heldkeys[vk];heldkeys[vk]=0;if(kind==2&&actionRecordCandidate==vk){actionRecordCandidate=0;DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);if(recording==2&&pid==GetCurrentProcessId())PostMessageW(controllerwnd,MSG_RECORD,vk,0);}if(!recording&&live&&(!live->c.enabled||!live->keyWanted))PostThreadMessageW(hooktid,MSG_REFRESH_HOOKS,0,0);return 1;}if(!down||!live||!running||shapeRecording||trayMenuActive)return CallNextHookEx(keyhook,n,msg,lp);if(heldkeys[vk])return 1;if(!recording&&!live->keys[vk])return CallNextHookEx(keyhook,n,msg,lp);int m=mods();if(recording){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);if(pid==GetCurrentProcessId()&&recording==2){int bit=recordModifierMask(vk),held=capturedModifiers();if(bit){actionRecordCandidate=(held||m)?0:vk;heldkeys[vk]=2;return 1;}actionRecordCandidate=0;heldkeys[vk]=1;PostMessageW(controllerwnd,MSG_RECORD,vk,m|held);return 1;}if(pid==GetCurrentProcessId()&&vk!=0x10&&vk!=0x11&&vk!=0x12&&vk!=0x5b&&vk!=0x5c&&!(vk>=0xa0&&vk<=0xa5)){heldkeys[vk]=1;PostMessageW(controllerwnd,MSG_RECORD,vk,m);return 1;}}if(!running||!live->c.enabled)return CallNextHookEx(keyhook,n,msg,lp);const auto&c=live->c;if(!(live->keys[vk]&(1u<<m)))return CallNextHookEx(keyhook,n,msg,lp);POINT cursor{};if(!GetCursorPos(&cursor))return CallNextHookEx(keyhook,n,msg,lp);Target t{};bool deferred=false;HWND hovered=gestureWindowAt(cursor);if((c.disableFullscreenGestures&&fullscreenTarget(hovered))||!targetForHook(hovered,t,deferred)||(!deferred&&excluded(c,t,2)))return CallNextHookEx(keyhook,n,msg,lp);int pr=profile(c,t);bool found=false;BindingRange range(*live,0,m,vk);for(int i=range.first;range.valid(i);i=range.advance(i)){auto&g=c.g[i];if(g.enabled&&g.hotkey==vk&&g.hotmods==m&&(deferred||scopeEligible(c,g,pr))){found=true;break;}}if(!found)return CallNextHookEx(keyhook,n,msg,lp);auto*j=allocateJob();if(!j)return CallNextHookEx(keyhook,n,msg,lp);j->s=live;retain(j->s);t.x=cursor.x;t.y=cursor.y;t.hasPoint=1;j->t=t;j->hotkey=vk;j->mods=m;j->deferred=deferred;if(postjob(j,true)){heldkeys[vk]=1;return 1;}return CallNextHookEx(keyhook,n,msg,lp);}
static Snapshot* initialSnapshot;
// UI-thread-owned reference to the last successfully posted snapshot.
static Snapshot* publishedSnapshot;
static void rememberPublished(Snapshot* s){if(s)retain(s);auto* old=publishedSnapshot;publishedSnapshot=s;release(old);}
static void configureHooks(){if(recording!=2)actionRecordCandidate=0;if(!live||shouldStop())return;bool wantMouse=(live->c.enabled&&live->mouseWanted)||shapeRecording||externalShapeButton,wantKey=(live->c.enabled&&live->keyWanted)||recording;
 // Keep the screenshot compatibility hook available even when gestures are
 // paused or no keyboard bindings exist. Failure of this optional hook must
 // not prevent an otherwise functional mouse-only engine from starting.
 if(!wantMouse&&mousehook&&!cap.button&&!blocked){UnhookWindowsHookEx(mousehook);mousehook=nullptr;}
 if(wantMouse&&!mousehook&&!shouldStop())mousehook=SetWindowsHookExW(14,hookproc,GetModuleHandleW(nullptr),0);
 if(!keyhook&&!shouldStop())keyhook=SetWindowsHookExW(13,keyboardproc,GetModuleHandleW(nullptr),0);
 bool ok=(!wantMouse||mousehook)&&(!wantKey||keyhook)&&!shouldStop();if(!ok){if(mousehook)UnhookWindowsHookEx(mousehook);if(keyhook)UnhookWindowsHookEx(keyhook);mousehook=keyhook=nullptr;screenshotKeys={};ownPrintScreen={};memset(heldkeys,0,sizeof(heldkeys));}
 if(!wantKey&&!recording)memset(heldkeys,0,sizeof(heldkeys));
 // The diagnostic-only hook is optional and must never disable real gestures.
 if(diagkeyhook&&(!mgdiag::enabled()||keyhook)){UnhookWindowsHookEx(diagkeyhook);diagkeyhook=nullptr;}
 if(mgdiag::enabled()&&!keyhook&&!diagkeyhook&&!shouldStop()){
  diagkeyhook=SetWindowsHookExW(13,diagnosticKeyboardProc,GetModuleHandleW(nullptr),0);
  MG_LOG("diagnostic keyboard observer installed",diagkeyhook!=nullptr);
 }
 InterlockedExchange(&mouseExpected,ok&&wantMouse?1:0);InterlockedExchange(&keyboardExpected,ok&&wantKey?1:0);InterlockedExchange(&hookok,ok?1:0);InterlockedExchange(&rulesActive,ok&&live->rules&&(wantMouse||wantKey)?1:0);if(metadataWake)SetEvent(metadataWake);
}
static DWORD CB hookmain(void*){MSG m{};PeekMessageW(&m,nullptr,0,0,0);live=initialSnapshot;initialSnapshot=nullptr;ownPid=GetCurrentProcessId(); 
#ifdef _WIN32
 DWORD ownLength=GetModuleFileNameW(nullptr,ownExecutable,520);if(!ownLength||ownLength>=520)ownExecutable[0]=0;
#endif
 configureHooks();SetEvent(hookready);PostMessageW(controllerwnd,MSG_ENGINE_READY,0,0);
 while(waitMessage(m)){if(m.message==MSG_CONFIG){Snapshot* next=(Snapshot*)m.lParam;Snapshot* old=live;live=next;releaseLater(old);long was=hookok;configureHooks();if(was!=hookok)PostMessageW(controllerwnd,MSG_ENGINE_READY,1,0);}
 else if(m.message==0x113&&!m.hwnd&&captureTimer&&m.wParam==captureTimer){if(!cap.s||cap.used)stopCaptureTimer();else expireCapture(GetTickCount());}
 else if(m.message==MSG_REPLAY_CLICK){replayQueuedClick(m.wParam,m.lParam);}
 else if(m.message==MSG_RELAY_JOB){relayJob((Job*)m.lParam);}
 else if(m.message==MSG_SHAPE_SESSION){shapeHookSession=(long)m.wParam;shapeHookWindow=(HWND)m.lParam;configureHooks();}
 else if(m.message==MSG_REFRESH_HOOKS){configureHooks();}else if(m.message==MSG_REARM){if(!cap.button&&!blocked&&mousehook){UnhookWindowsHookEx(mousehook);mousehook=nullptr;configureHooks();(void)0;PostMessageW(controllerwnd,MSG_ENGINE_READY,1,0);}}
 else if(m.message==MSG_WARM_METADATA){acceptWarmMetadata((WarmMetadata*)m.lParam);}
 else if(m.message==MSG_METADATA){auto*d=(MetadataPair*)m.lParam;cacheTarget(d->cursor,d->tick);cacheTarget(d->foreground,d->tick);freep(d);InterlockedExchange(&metadataPending,0);}
 else{TranslateMessage(&m);DispatchMessageW(&m);}}
 if(mousehook)UnhookWindowsHookEx(mousehook);if(keyhook)UnhookWindowsHookEx(keyhook);if(diagkeyhook)UnhookWindowsHookEx(diagkeyhook);diagkeyhook=nullptr;InterlockedExchange(&hookok,0);InterlockedExchange(&rulesActive,0);resetcap();release(live);live=nullptr;if(running){InterlockedExchange(&mouseExpected,0);InterlockedExchange(&keyboardExpected,0);(void)0;PostMessageW(controllerwnd,MSG_ENGINE_READY,1,0);}while(PeekMessageW(&m,nullptr,0,0,1)){if(m.message==MSG_CONFIG)release((Snapshot*)m.lParam);else if(m.message==MSG_METADATA||m.message==MSG_WARM_METADATA)freep((void*)m.lParam);else if(m.message==MSG_RELAY_JOB)finishJob((Job*)m.lParam);}return 0;}
struct Result{int ok,score,conflictId,otherId;W name[196];Result* next;};
static void resultGestureName(W* out,int cap,const RuntimeConfig&c,const RuntimeGesture&g){
 out[0]=0;if(g.profile)for(int i=0;i<c.na;i++)if(c.a[i].id==g.profile){if(*c.a[i].name){cp(out,c.a[i].name,cap);cat(out,L" - ",cap);}break;}cat(out,g.name,cap);
}
static Result* recognitionNotice(const RuntimeConfig&c,int idx,int score){if(!c.showGestureNames||idx<0||idx>=c.ng)return nullptr;auto*r=(Result*)alloc(sizeof(Result));if(r){r->ok=2;r->score=score;resultGestureName(r->name,196,c,c.g[idx]);}return r;}
// Only accept result pointers allocated and registered by this process. Lock is never used by a low-level hook.
static volatile long resultLock=0;static Result* pendingResults=nullptr;
static void lockResults(){while(InterlockedExchange(&resultLock,1))Sleep(0);}
static void unlockResults(){InterlockedExchange(&resultLock,0);}
static Result* takeResult(Result* requested){lockResults();Result** link=&pendingResults;while(*link&&*link!=requested)link=&(*link)->next;Result* result=*link;if(result)*link=result->next;unlockResults();return result;}
static inline void deliver(Result*r){if(!r)return;lockResults();if(running){r->next=pendingResults;pendingResults=r;if(PostMessageW(controllerwnd,MSG_RESULT,0,(LP)r)){unlockResults();return;}pendingResults=r->next;}unlockResults();freep(r);}
static void clearResults(){lockResults();Result* r=pendingResults;pendingResults=nullptr;unlockResults();while(r){Result* next=r->next;freep(r);r=next;}}
// Parallel macros own a heap-backed batch, so cancellation never leaves
// running threads referencing the dispatcher stack or a freed configuration.
struct ParallelBatch;
struct ParallelStep{ParallelBatch* batch;RuntimeAction a;bool ok;};
struct ParallelBatch{volatile long refs;H gate;Target target;ParallelStep steps[MAXA];};
static void releaseBatch(ParallelBatch*b){if(InterlockedExchangeAdd(&b->refs,-1)==1){CloseHandle(b->gate);freep(b);}}
static DWORD CB parallelStep(void*p){auto&s=*(ParallelStep*)p;auto*b=s.batch;WaitForSingleObject(b->gate,0xffffffff);MG_LOG("parallel action type target pid",s.a.type,(up)b->target.hwnd,b->target.pid);s.ok=running&&execute(s.a,b->target);MG_LOG("parallel action result type success",s.a.type,s.ok);releaseBatch(b);return 0;}
static bool executeSteps(const RuntimeGesture&g,const Target&t){if(!g.parallel){for(int i=0;i<g.steps;i++){MG_LOG("action step index type target pid",i,g.actions[i].type,(up)t.hwnd,t.pid);bool ok=running&&execute(g.actions[i],t,g.steps>1);MG_LOG("action step result index type success",i,g.actions[i].type,ok);if(!ok)return false;}return true;}
 auto*b=(ParallelBatch*)alloc(sizeof(ParallelBatch));if(!b)return false;b->refs=1;b->gate=CreateEventW(nullptr,1,0,nullptr);if(!b->gate){freep(b);return false;}b->target=t;H threads[MAXA]{};bool ok=true;
 for(int i=0;i<g.steps;i++){b->steps[i].batch=b;b->steps[i].a=g.actions[i];InterlockedIncrement(&b->refs);threads[i]=CreateThread(nullptr,0,parallelStep,&b->steps[i],0,nullptr);if(!threads[i]){releaseBatch(b);ok=false;}}
 SetEvent(b->gate);for(int i=0;i<g.steps;i++)if(threads[i]){H wait[]={engineStop,threads[i]};DWORD r=WaitForMultipleObjects(2,wait,0,0xffffffff);if(r!=1||!b->steps[i].ok)ok=false;CloseHandle(threads[i]);}releaseBatch(b);return ok;}
static DWORD CB actionmain(void*){MSG m{};PeekMessageW(&m,nullptr,0,0,0);SetEvent(actionready);while(waitMessage(m)){if(m.message!=MSG_EXECUTE)continue;Job*j=(Job*)m.lParam;auto&g=j->s->c.g[j->selectedIndex];InterlockedExchange(&actionStarted,1);MG_LOG("dispatch begin job target child pid gestureID score steps parallel",(up)j,(up)j->t.hwnd,(up)j->t.child,j->t.pid,g.id,j->quality,g.steps,g.parallel);bool ok=running&&executeSteps(g,j->t);MG_LOG("dispatch end job success",(up)j,ok);Result*r=(Result*)alloc(sizeof(Result));if(r){r->ok=ok?1:-1;r->score=j->quality;resultGestureName(r->name,196,j->s->c,g);deliver(r);}finishJob(j);}while(PeekMessageW(&m,nullptr,0,0,1))if(m.message==MSG_EXECUTE)finishJob((Job*)m.lParam);return 0;}
// Verify uncertain identities and external global fallbacks on the worker,
// not in the mouse hook. Never interpret a failed executable query as an
// unmatched application.
static bool refreshRecognitionTarget(Job& j){
 Target fresh=identity(j.t.hwnd);
 if(!fresh.hwnd||fresh.hwnd!=j.t.hwnd||fresh.pid!=j.t.pid)return false;
#ifdef _WIN32
 if(fresh.pid==ownPid){
  DWORD n=GetModuleFileNameW(nullptr,fresh.exe,520);
  if(!n||n>=520)fresh.exe[0]=0;
 }else if(j.s->pathRules||mgdiag::enabled()){
  H process=OpenProcess(0x1000,0,fresh.pid);
  if(process){DWORD n=520;if(!QueryFullProcessImageNameW(process,0,fresh.exe,&n))fresh.exe[0]=0;CloseHandle(process);}
 }
 if(!GetClassNameW(fresh.hwnd,fresh.cls,128))return false;
 GetWindowTextW(fresh.hwnd,fresh.title,256);
#else
 fresh=target(j.t.hwnd);
#endif
 if(j.s->pathRules&&!*fresh.exe)return false;
 Target verified=identity(j.t.hwnd);
 if(verified.hwnd!=fresh.hwnd||verified.pid!=fresh.pid)return false;
 fresh.child=j.t.child;fresh.x=j.t.x;fresh.y=j.t.y;fresh.hasPoint=j.t.hasPoint;
 fresh.inputSafety=j.t.inputSafety;j.t=fresh;return true;
}
static DWORD CB workmain(void*){MSG m{};PeekMessageW(&m,nullptr,0,0,0);SetEvent(workready);while(waitMessage(m)){if(m.message==MSG_RELEASE_SNAPSHOT){release((Snapshot*)m.lParam);continue;}if(m.message!=MSG_JOB)continue;Job*j=(Job*)m.lParam;if(!running){finishJob(j);continue;}int q=0,idx=-1,conflictId=0,otherId=0,closest=-1;MatchTrace trace{};bool diagnostic=mgdiag::enabled();
 bool verified=false,identityOK=true;
 if(!j->direct&&(j->deferred||(j->s->pathRules&&!*j->t.exe))){identityOK=refreshRecognitionTarget(*j);verified=identityOK;}
 if(identityOK)idx=choose(*j,q,&conflictId,&otherId,&closest,diagnostic?&trace:nullptr);
 if(identityOK&&!verified&&!j->direct&&j->s->rules&&j->t.pid!=ownPid&&(idx<0||j->s->c.g[idx].profile==0)){
  Target before=j->t;
  identityOK=refreshRecognitionTarget(*j);verified=identityOK;
  if(identityOK&&(!eq(before.exe,j->t.exe)||!eq(before.cls,j->t.cls)||!eq(before.title,j->t.title)))
   idx=choose(*j,q,&conflictId,&otherId,&closest,diagnostic?&trace:nullptr);
 }
 if(!identityOK){idx=-1;q=-3;closest=-1;conflictId=otherId=0;trace=MatchTrace{};}
 MG_LOG("recognition job index score conflict other",(up)j,idx,q,conflictId,otherId);
 if(diagnostic){
  MG_LOG("recognition scopes job profile localID localScore globalID globalScore selectedProfile threshold",(up)j,trace.profileId,trace.localId,trace.localScore,trace.globalId,trace.globalScore,idx>=0?j->s->c.g[idx].profile:-1,j->s->c.sensitivity);
  MG_LOG("recognition identity job hwnd pid deferred refreshed valid",(up)j,(up)j->t.hwnd,j->t.pid,j->deferred,verified,identityOK);
#ifdef _WIN32
  mgdiag::executable((up)j,j->t.pid,j->t.exe);
#endif
 }if(idx>=0){j->selectedIndex=idx;j->quality=j->direct?-1:q;Result* notice=recognitionNotice(j->s->c,idx,j->quality);if(running&&PostThreadMessageW(actiontid,MSG_EXECUTE,0,(LP)j)){deliver(notice);continue;}freep(notice);q=-3;}Result*r=(Result*)alloc(sizeof(Result));if(r){r->ok=0;r->score=q;r->conflictId=conflictId;r->otherId=otherId;if(q>=0&&closest>=0&&closest<j->s->c.ng)resultGestureName(r->name,196,j->s->c,j->s->c.g[closest]);deliver(r);}finishJob(j);}while(PeekMessageW(&m,nullptr,0,0,1)){if(m.message==MSG_JOB)finishJob((Job*)m.lParam);else if(m.message==MSG_RELEASE_SNAPSHOT)release((Snapshot*)m.lParam);}return 0;}
static inline Snapshot* snapshot(const Config&c){return buildSnapshot(c);}
static inline void publish(const Config&c){MG_LOG("config published enabled gestures apps exclusions button threshold sensitivity",c.enabled,c.ng,c.na,c.ne,c.button,c.threshold,c.sensitivity);if(!running||!hooktid||!hookready||WaitForSingleObject(hookready,0)!=0||shouldStop())return;if(hookok&&publishedSnapshot&&sameRuntimeConfig(c,*publishedSnapshot))return;auto*s=buildSnapshot(c,publishedSnapshot);if(!s){(void)0;return;}retain(s);if(PostThreadMessageW(hooktid,MSG_CONFIG,0,(LP)s)){rememberPublished(s);}else{release(s);(void)0;}release(s);}
static inline void hotjob(const Config&c,int vk,int m){if(screenshotShortcut(vk,m)||!c.enabled||!running)return;auto*s=snapshot(c);if(!s)return;Job*j=allocateJob();if(!j){release(s);return;}j->s=s;POINT p{};if(!GetCursorPos(&p)){release(s);freep(j);return;}j->t=target(gestureWindowAt(p));j->t.x=p.x;j->t.y=p.y;j->t.hasPoint=1;j->hotkey=vk;j->mods=m;postjob(j);}
