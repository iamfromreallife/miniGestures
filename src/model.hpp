#pragma once
#include <algorithm>
#include <new>
#include "base.hpp"
#include <stddef.h>
#include "recognition.hpp"
constexpr int MAXA=8;
constexpr int TASK_VIEW_ACTION=34, RETIRED_DELAY_ACTION=46, SHOW_MINIGESTURES_ACTION=62, FIRST_DESKTOP_ACTION=63, LAST_DESKTOP_ACTION=64, RETIRED_ACTION_ID=65, KILL_APP_ACTION=66, BROWSER_HOME_ACTION=67, TOGGLE_HIDDEN_FILES_ACTION=68, TOGGLE_ALL_HIDDEN_FILES_ACTION=69, REFRESH_EXPLORER_ACTION=70, ACTION_COUNT=71;
static inline bool retiredAction(int type){return type==RETIRED_ACTION_ID||type==RETIRED_DELAY_ACTION;}
static inline bool elevationAction(int type){return type==23||type==KILL_APP_ACTION;}
struct Act{int type;W arg[256];};
// Editor-only copy-on-write samples. Runtime snapshots own a flat copy;
// the input hook never allocates or shares this mutable storage.
struct ShapeStorage{
 using Sample=P[N];
 struct Block{up refs;int capacity;};
 Block* block=nullptr;
 static Sample* data(Block* b){return b?reinterpret_cast<Sample*>(b+1):nullptr;}
 void release(){if(block&&!--block->refs)freep(block);block=nullptr;}
 ShapeStorage()=default;
 ShapeStorage(const ShapeStorage& o):block(o.block){if(block)++block->refs;}
 ShapeStorage& operator=(const ShapeStorage& o){if(this!=&o){if(o.block)++o.block->refs;release();block=o.block;}return *this;}
 ~ShapeStorage(){release();}
 int capacity()const{return block?block->capacity:0;}
 const Sample* data()const{return data(block);}
 operator const Sample*()const{return data();}
 const Sample& operator[](int i)const{return data()[i];}
 // Every write explicitly requests unique storage, and can fail safely.
 bool reserve(int n){
  if(n<0)return false;if(!n)return true;
  int old=capacity();if(block&&block->refs==1&&n<=old)return true;
  int cap=old?old:1;while(cap<n){if(cap>0x7fffffff/2){cap=n;break;}cap*=2;}
  if((up)cap>((up)-1-sizeof(Block))/sizeof(Sample))return false;
  auto* next=(Block*)allocRaw(sizeof(Block)+(up)cap*sizeof(Sample));if(!next)return false;
  next->refs=1;next->capacity=cap;
  if(old)memcpy(data(next),data(),(up)old*sizeof(Sample));
  if(cap>old)memset(data(next)+old,0,(up)(cap-old)*sizeof(Sample));
  release();block=next;return true;
 }
 Sample& write(int i){return data(block)[i];} // requires successful reserve
};
struct Gesture{int id,profile,enabled,button,mods,trigger,hotkey,hotmods,sensitivity,count,steps,parallel,preventGlobal;W name[96],folder[96];ShapeStorage samples;Act actions[MAXA];};
static inline bool validSamples(const Gesture& g){return g.count>=0&&g.count<=g.samples.capacity();}
static inline bool sameSamples(const Gesture& a,const Gesture& b){
 return a.count==b.count&&(!a.count||a.samples.data()==b.samples.data()||
  !memcmp(a.samples.data(),b.samples.data(),(up)a.count*sizeof(P)*N));
}
static inline bool sameEditorGesture(const Gesture& a,const Gesture& b){
 return !memcmp(&a,&b,offsetof(Gesture,folder)+sizeof(a.folder))&&sameSamples(a,b)&&
  !memcmp(a.actions,b.actions,sizeof(a.actions));
}
// Replace one action without touching neighbors; append uses index -1.
static inline int commitAction(Gesture& g,int index,const Act& next){if(next.type<0||next.type>=ACTION_COUNT||retiredAction(next.type)||index< -1||index>=g.steps||(index==-1&&g.steps>=MAXA))return -1;if(index==-1)index=g.steps++;g.actions[index]=next;return index;}
static inline bool hasTrigger(const Gesture&g){return g.hotkey>0||(g.trigger==0?g.count>0:g.trigger>=1&&g.trigger<=7);}
struct Rule{int id,enabled,mode,inherit,uiOrder;W name[96],exe[260],cls[128],title[128],path[260],folder[96];};
struct GlobalBlock{int profile,gesture;};
struct Category{int profile,collapsed,uiOrder;W name[96];};
struct ConfigScalars{int version,lang,enabled,button,threshold,overlay,closeTray,startTray,nextid,ng,na,ne,winx,winy,winw,winh,maximized,sensitivity,nc,skipDeleteConfirm,layoutRevision,startWithWindows,adminWindows,theme,alwaysOnTop,trailColor,trailWidth,taskbarGestures,disableFullscreenGestures,settingsX,settingsY,settingsPositionSaved,showGestureNames,indicatorX,indicatorY,indicatorPositionSaved,updateMode,updateLastCheck,indicatorSeconds,ignoredUpdateMajor,ignoredUpdateMinor,ignoredUpdatePatch,gestureTimeoutMs,nb,allowRemoteInput,actionWindowWidth,actionWindowHeight,actionWindowX,actionWindowY,actionWindowPositionSaved;};
// Heap-backed trivial records. Capacity grows geometrically; callers reserve
// before changing counts. No allocations are made by the input hook.
template<class T> struct Records{
 T* p=nullptr;int capacity=0;
 Records()=default;Records(const Records&)=delete;Records& operator=(const Records&)=delete;
 ~Records(){freep(p);}
 void clear(){freep(p);p=nullptr;capacity=0;}
 bool reserve(int n){if(n<0)return false;if(n<=capacity)return true;int k=capacity?capacity:1;while(k<n){if(k>0x7fffffff/2){k=n;break;}k*=2;}if((up)k>((up)-1)/sizeof(T))return false;T*q=(T*)allocRaw(sizeof(T)*(up)k);if(!q)return false;if(capacity)memcpy(q,p,sizeof(T)*(up)capacity);memset(q+capacity,0,sizeof(T)*(up)(k-capacity));freep(p);p=q;capacity=k;return true;}
 T& operator[](int i){return p[i];}const T& operator[](int i)const{return p[i];}
 operator T*(){return p;}operator const T*()const{return p;}
 void swap(Records& o){T*t=p;p=o.p;o.p=t;int n=capacity;capacity=o.capacity;o.capacity=n;}
};
// Gesture owns a reference-counted buffer, so it must never be copied
// with memcpy or memset. Retain the same Records API for all callers.
template<> struct Records<Gesture>{
 Gesture* p=nullptr;int capacity=0;
 Records()=default;Records(const Records&)=delete;Records& operator=(const Records&)=delete;
 ~Records(){clear();}
 void clear(){for(int i=0;i<capacity;++i)p[i].~Gesture();freep(p);p=nullptr;capacity=0;}
 bool reserve(int n){
  if(n<0)return false;if(n<=capacity)return true;
  int k=capacity?capacity:1;while(k<n){if(k>0x7fffffff/2){k=n;break;}k*=2;}
  if((up)k>((up)-1)/sizeof(Gesture))return false;
  auto* q=(Gesture*)allocRaw(sizeof(Gesture)*(up)k);if(!q)return false;
  for(int i=0;i<k;++i){new(q+i) Gesture{};if(i<capacity)q[i]=p[i];}
  clear();p=q;capacity=k;return true;
 }
 Gesture& operator[](int i){return p[i];}const Gesture& operator[](int i)const{return p[i];}
 operator Gesture*(){return p;}operator const Gesture*()const{return p;}
 void swap(Records& o){std::swap(p,o.p);std::swap(capacity,o.capacity);}
};
static inline bool addCount(int a,int b,int& n){if(a<0||b<0||a>0x7ffffffe - b)return false;n=a+b;return true;}
template<class T> static inline bool reserveMore(Records<T>& r,int count,int add=1){int n;return addCount(count,add,n)&&r.reserve(n);}
struct Config:ConfigScalars{
 Records<Category> categories;Records<Gesture> g;Records<Rule> a,e;Records<GlobalBlock> blocks;
 Config():ConfigScalars{}{} Config(const Config&)=delete;Config&operator=(const Config&)=delete;
 void clear(){blocks.clear();categories.clear();g.clear();a.clear();e.clear();static_cast<ConfigScalars&>(*this)={};}
 void swap(Config& o){ConfigScalars v=*this;static_cast<ConfigScalars&>(*this)=o;static_cast<ConfigScalars&>(o)=v;blocks.swap(o.blocks);categories.swap(o.categories);g.swap(o.g);a.swap(o.a);e.swap(o.e);}
 bool validCounts()const{return nb>=0&&nb<=blocks.capacity&&ng>=0&&ng<=g.capacity&&na>=0&&na<=a.capacity&&ne>=0&&ne<=e.capacity&&nc>=0&&nc<=categories.capacity;}
 bool copyFrom(const Config& o){if(!o.validCounts())return false;Config t;if(!t.g.reserve(o.ng)||!t.a.reserve(o.na)||!t.e.reserve(o.ne)||!t.categories.reserve(o.nc)||!t.blocks.reserve(o.nb))return false;static_cast<ConfigScalars&>(t)=o;for(int i=0;i<o.ng;++i)t.g[i]=o.g[i];if(o.na)memcpy(t.a.p,o.a.p,sizeof(Rule)*(up)o.na);if(o.ne)memcpy(t.e.p,o.e.p,sizeof(Rule)*(up)o.ne);if(o.nc)memcpy(t.categories.p,o.categories.p,sizeof(Category)*(up)o.nc);if(o.nb)memcpy(t.blocks.p,o.blocks.p,sizeof(GlobalBlock)*(up)o.nb);swap(t);return true;}
};
#include "hotkey.hpp"
// Cached action operands are used only for canonical, layout-independent VK
// strings. Legacy localized key names still resolve at execution time.
struct RuntimeAction{int type;W arg[256];int key,mods,separator;};
static_assert(offsetof(RuntimeAction,key)==sizeof(Act));
static inline void prepareAction(RuntimeAction& d,const Act& a){
 memcpy(&d,&a,sizeof(Act));d.key=d.mods=0;d.separator=-1;
 if(a.type==0){
  const W* last=a.arg;for(const W* p=a.arg;*p;p++)if(*p==L'+')last=p+1;
  if(fold(last[0])==L'v'&&fold(last[1])==L'k'){
   int key=0,mods=0;if(parsekey(a.arg,key,mods)){W canonical[256]{};canonicalHotkey(key,mods,canonical,256);if(eq(canonical,a.arg)){d.key=key;d.mods=mods;}}
  }
 }else if(a.type==22||a.type==23){int i=0;while(a.arg[i]&&a.arg[i]!=L'|')++i;d.separator=i;}
}
// Editor records retain their existing fixed arrays and JSON representation.
// Runtime records hold the same metadata and only the populated shape/action data.
struct RuntimeGesture{
 int id,profile,enabled,button,mods,trigger,hotkey,hotmods,sensitivity,count,steps,parallel,preventGlobal;
 W name[96];P (*samples)[N];RuntimeAction* actions;
};
static_assert(offsetof(RuntimeGesture,name)==offsetof(Gesture,name));
static_assert(offsetof(RuntimeGesture,samples)>=offsetof(Gesture,folder));
static inline void copyRuntimeGesture(RuntimeGesture& dst,const Gesture& src,P (*&samples)[N],RuntimeAction*& actions){
 memcpy(&dst,&src,offsetof(Gesture,folder));dst.samples=samples;dst.actions=actions;
 if(src.count)memcpy(samples,src.samples.data(),(up)src.count*sizeof(src.samples[0]));
 for(int k=0;k<src.steps;k++)prepareAction(actions[k],src.actions[k]);
 samples+=src.count;actions+=src.steps;
}
static inline bool sameRuntimeGesture(const Gesture& src,const RuntimeGesture& dst){
 if(memcmp(&src,&dst,offsetof(Gesture,folder))||(src.count&&memcmp(src.samples.data(),dst.samples,(up)src.count*sizeof(src.samples[0]))))return false;
 for(int k=0;k<src.steps;k++)if(memcmp(&src.actions[k],&dst.actions[k],sizeof(Act)))return false;return true;
}
struct PreparedRule{mgregex::Program* fields[4];};
struct RuntimeConfig:ConfigScalars{RuntimeGesture* g;Rule* a;Rule* e;GlobalBlock* blocks;GlobalBlock* sortedBlocks;PreparedRule* prepared;};
static inline void prepareRules(RuntimeConfig& c){
 const up count=(up)c.na+c.ne;if(!count||count>((up)-1)/sizeof(PreparedRule))return;
 bool any=false;for(up i=0;i<count&&!any;i++){const auto& r=i<(up)c.na?c.a[i]:c.e[i-c.na];if(r.enabled)any=mgregex::is(r.exe)||mgregex::is(r.path)||mgregex::is(r.cls)||mgregex::is(r.title);}
 if(!any)return;
 c.prepared=(PreparedRule*)alloc(count*sizeof(PreparedRule));if(!c.prepared)return;
 for(up i=0;i<count;i++){const auto& r=i<(up)c.na?c.a[i]:c.e[i-c.na];if(!r.enabled)continue;const W* fields[]={r.exe,r.path,r.cls,r.title};for(int k=0;k<4;k++)if(mgregex::is(fields[k]))c.prepared[i].fields[k]=mgregex::prepare(fields[k]);}
}
static inline void releaseRules(RuntimeConfig& c){
 if(!c.prepared)return;for(up i=0;i<(up)c.na+c.ne;i++)for(auto* p:c.prepared[i].fields)freep(p);freep(c.prepared);c.prepared=nullptr;
}
// Rocker right always starts with the left button, independently of the default.
template<class G> static inline int activationButton(const ConfigScalars&c,const G&g){return g.trigger==6?1:(g.button?g.button:c.button);}
struct BindingEntry{int key,profile,index;};
struct BindingIndex{int count;BindingEntry* entries(){return reinterpret_cast<BindingEntry*>(this+1);}const BindingEntry* entries()const{return reinterpret_cast<const BindingEntry*>(this+1);}};
struct Snapshot{BindingIndex* index;mgangular::Signature* angular;up* angularOffsets;volatile long refs;unsigned char buttons[6][16];u16 keys[256];bool rules,pathRules,exclusionRules,mouseWanted,keyWanted;RuntimeConfig c;};
static_assert(alignof(Snapshot)>=alignof(RuntimeGesture)&&alignof(RuntimeGesture)>=alignof(Rule)&&alignof(Rule)>=alignof(P)&&alignof(P)>=alignof(RuntimeAction),"Runtime snapshot alignment");
static inline void retain(Snapshot*s){InterlockedIncrement(&s->refs);} static inline void release(Snapshot*s){if(s&&InterlockedExchangeAdd(&s->refs,-1)==1){releaseRules(s->c);freep(s->c.sortedBlocks);freep(s->angularOffsets);freep(s->angular);freep(s->index);freep(s);}}
// Immutable runtime snapshots contain only existing gestures and rules, not the
// editor's unused fixed capacity or category records. Keep one slot for Test.
// All offsets remain naturally aligned. Every multiplication is bounded
// by the validated int record counts and x64 size_t capacity.
static inline bool runtimePayload(const Config& c,up& shapes,up& actions){
 shapes=actions=0;for(int i=0;i<c.ng;i++){const auto& g=c.g[i];if(!validSamples(g)||g.steps<0||g.steps>MAXA)return false;if((up)g.count>((up)-1)/sizeof(P)/N-shapes)return false;shapes+=g.count;actions+=g.steps;}return true;
}
static inline up snapshotBytes(const Config& c,up shapes,up actions){
 return sizeof(Snapshot)+sizeof(RuntimeGesture)*maxn(1,c.ng)+sizeof(Rule)*((up)c.na+c.ne)+sizeof(GlobalBlock)*(up)c.nb+sizeof(P)*N*shapes+sizeof(RuntimeAction)*actions;
}
// Sorted sparse entries replace dense per-key head tables; a mouse binding has
// one generic entry for capture and one exact trigger entry for recognition.
static constexpr int mouseBindingBase=0,triggerBindingBase=96,keyBindingBase=864;
static inline int mouseBindingKey(int b,int m){return mouseBindingBase+b*16+m;}
static inline int triggerBindingKey(int b,int m,int trigger){return triggerBindingBase+(b*16+m)*8+trigger;}
static inline int keyBindingKey(int vk,int m){return keyBindingBase+vk*16+m;}
static inline void indexBindings(Snapshot& s){
 const auto& c=s.c;if(c.ng<=0)return;
 up maxEntries=3*(up)c.ng;if(maxEntries>0x7fffffffu||maxEntries>((up)-1-sizeof(BindingIndex))/sizeof(BindingEntry))return;
 auto* x=(BindingIndex*)allocRaw(sizeof(BindingIndex)+maxEntries*sizeof(BindingEntry));if(!x)return;x->count=0;
 auto add=[&](int key,int i){x->entries()[x->count++]={key,c.g[i].profile,i};};
 for(int i=0;i<c.ng;i++){const auto& g=c.g[i];if(!g.enabled)continue;int b=activationButton(c,g);
  if(b>=1&&b<=5&&g.mods>=0&&g.mods<16){add(mouseBindingKey(b,g.mods),i);if(g.trigger>=0&&g.trigger<8)add(triggerBindingKey(b,g.mods,g.trigger),i);}
  if(g.hotkey>0&&g.hotkey<256&&g.hotmods>=0&&g.hotmods<16)add(keyBindingKey(g.hotkey,g.hotmods),i);
 }
 std::sort(x->entries(),x->entries()+x->count,[](const BindingEntry&a,const BindingEntry&b){return a.key<b.key||(a.key==b.key&&(a.profile<b.profile||(a.profile==b.profile&&a.index<b.index)));});s.index=x;
}
struct BindingRange{
 const Snapshot& s;const BindingEntry* entries=nullptr;int cursor=0,count=0,wanted=-1,profileFilter=-1,first=0;
 bool accepts(const BindingEntry& e)const{return e.key==wanted&&(profileFilter<0||e.profile==profileFilter);}
 BindingRange(const Snapshot& snap,int button,int mods,int key=0,int trigger=-1,int profile=-1):s(snap),profileFilter(profile){
  if(!s.index||mods<0||mods>=16)return;
  if(key>0&&key<256)wanted=keyBindingKey(key,mods);
  else if(!key&&button>=1&&button<=5)wanted=trigger>=0&&trigger<8?triggerBindingKey(button,mods,trigger):mouseBindingKey(button,mods);
  else return;
  entries=s.index->entries();count=s.index->count;int lo=0,hi=count;
  while(lo<hi){int mid=lo+(hi-lo)/2;if(entries[mid].key<wanted||(entries[mid].key==wanted&&profileFilter>=0&&entries[mid].profile<profileFilter))lo=mid+1;else hi=mid;}cursor=lo;
  first=cursor<count&&accepts(entries[cursor])?entries[cursor].index:-1;
 }
 int advance(int i){if(!entries)return i+1;++cursor;return cursor<count&&accepts(entries[cursor])?entries[cursor].index:-1;}
 bool valid(int i)const{return i>=0&&i<s.c.ng;}
};
// Cache only populated samples, rather than sixteen signatures per gesture.
static inline void cacheAngular(Snapshot& s,const Snapshot* previous=nullptr){
 const auto& c=s.c;if(c.ng<=0)return;
 up total=0;for(int i=0;i<c.ng;i++){const auto& g=c.g[i];if(g.enabled&&g.steps&&!g.trigger&&g.count>0)total+=(up)g.count;}
 if(!total||total>((up)-1)/sizeof(mgangular::Signature)||(up)c.ng>((up)-1)/sizeof(up))return;
 auto* offsets=(up*)allocRaw((up)c.ng*sizeof(up));if(!offsets)return;
 auto* signatures=(mgangular::Signature*)allocRaw(total*sizeof(mgangular::Signature));if(!signatures){freep(offsets);return;}
 up at=0;for(int i=0;i<c.ng;i++){
  const auto& g=c.g[i];offsets[i]=at;if(!g.enabled||!g.steps||g.trigger||g.count<=0)continue;
  const RuntimeGesture* old=nullptr;up oldOffset=0;
  if(previous&&previous->angular){const auto& p=previous->c;int index=-1;
   if(i<p.ng&&p.g[i].id==g.id)index=i;else for(int j=0;j<p.ng;j++)if(p.g[j].id==g.id){index=j;break;}
   if(index>=0){const auto& candidate=p.g[index];if(candidate.enabled&&candidate.steps&&!candidate.trigger&&candidate.count>0){old=&candidate;oldOffset=previous->angularOffsets[index];}}
  }
  for(int k=0;k<g.count;k++){bool reused=false;
   // Linear reuse for unchanged samples; recompute moved/edited ones.
   // Avoid the former quadratic scan when a gesture has many shapes.
   if(old&&k<old->count&&!memcmp(g.samples[k],old->samples[k],sizeof(g.samples[k]))){signatures[at]=previous->angular[oldOffset+k];reused=true;}
   if(!reused&&k>0&&!memcmp(g.samples[k],g.samples[k-1],sizeof(g.samples[k]))){signatures[at]=signatures[at-1];reused=true;}
   if(!reused)signatures[at]=mgangular::signature(g.samples[k],N);++at;
  }
 }
 s.angularOffsets=offsets;s.angular=signatures;
}
static inline Snapshot* buildSnapshot(const Config&c,const Snapshot* previous=nullptr){up shapes=0,actions=0;if(!c.validCounts()||!runtimePayload(c,shapes,actions))return nullptr;up bytes=snapshotBytes(c,0,actions);if(shapes>((up)-1-bytes)/(sizeof(P)*N))return nullptr;auto*s=(Snapshot*)allocRaw(bytes+shapes*sizeof(P)*N);if(s){memset(s,0,sizeof(Snapshot));s->refs=1;static_cast<ConfigScalars&>(s->c)=c;s->c.g=(RuntimeGesture*)(s+1);s->c.a=(Rule*)(s->c.g+maxn(1,c.ng));s->c.e=s->c.a+c.na;s->c.blocks=(GlobalBlock*)(s->c.e+c.ne);if(c.nb){memcpy(s->c.blocks,c.blocks.p,sizeof(GlobalBlock)*(up)c.nb);if(c.nb>=8){s->c.sortedBlocks=(GlobalBlock*)allocRaw((up)c.nb*sizeof(GlobalBlock));if(s->c.sortedBlocks){memcpy(s->c.sortedBlocks,c.blocks.p,(up)c.nb*sizeof(GlobalBlock));std::sort(s->c.sortedBlocks,s->c.sortedBlocks+c.nb,[](const GlobalBlock&a,const GlobalBlock&b){return a.profile<b.profile||(a.profile==b.profile&&a.gesture<b.gesture);});}}}auto* sampleStorage=reinterpret_cast<P(*)[N]>(s->c.blocks+c.nb);auto* actionStorage=reinterpret_cast<RuntimeAction*>(sampleStorage+shapes);for(int i=0;i<c.ng;i++)copyRuntimeGesture(s->c.g[i],c.g[i],sampleStorage,actionStorage);if(c.na)memcpy(s->c.a,c.a.p,sizeof(Rule)*c.na);if(c.ne)memcpy(s->c.e,c.e.p,sizeof(Rule)*c.ne);for(int i=0;i<c.na;i++)if(c.a[i].enabled&&(*c.a[i].exe||*c.a[i].cls||*c.a[i].title||*c.a[i].path)){s->rules=true;s->pathRules|=*c.a[i].exe!=0||*c.a[i].path!=0;}for(int i=0;i<c.ne;i++)if(c.e[i].enabled&&(*c.e[i].exe||*c.e[i].cls||*c.e[i].title||*c.e[i].path)){s->rules=true;s->exclusionRules=true;s->pathRules|=*c.e[i].exe!=0||*c.e[i].path!=0;}for(int i=0;i<c.ng;i++){auto&g=c.g[i];if(!g.enabled||!g.steps)continue;if(g.hotkey>0&&g.hotkey<256&&g.hotmods>=0&&g.hotmods<16)s->keys[g.hotkey]|=(u16)(1u<<g.hotmods),s->keyWanted=true;int b=activationButton(c,g);if(b>=1&&b<=5&&g.mods>=0&&g.mods<16&&g.trigger>=0&&g.trigger<8&&(g.trigger||g.count))s->buttons[b][g.mods]|=1<<g.trigger,s->mouseWanted=true;}indexBindings(*s);prepareRules(s->c);cacheAngular(*s,previous);}return s;}
static inline bool sameRuntimeRule(const Rule& a,const Rule& b){return !memcmp(&a,&b,offsetof(Rule,uiOrder))&&!memcmp(a.name,b.name,offsetof(Rule,folder)-offsetof(Rule,name));}
static inline bool sameRuntimeConfig(const Config& c,const Snapshot& s){
 const auto& r=s.c;if(c.ng!=r.ng||c.na!=r.na||c.ne!=r.ne||c.nb!=r.nb)return false;
 ConfigScalars a=c,b=r;
 a.winx=b.winx=0;a.winy=b.winy=0;a.winw=b.winw=0;a.winh=b.winh=0;a.maximized=b.maximized=0;a.actionWindowWidth=b.actionWindowWidth=0;a.actionWindowHeight=b.actionWindowHeight=0;a.actionWindowX=b.actionWindowX=0;a.actionWindowY=b.actionWindowY=0;a.actionWindowPositionSaved=b.actionWindowPositionSaved=0;
 a.nc=b.nc=0;a.settingsX=b.settingsX=0;a.settingsY=b.settingsY=0;a.settingsPositionSaved=b.settingsPositionSaved=0;
 a.indicatorX=b.indicatorX=0;a.indicatorY=b.indicatorY=0;a.indicatorPositionSaved=b.indicatorPositionSaved=0;
 a.lang=b.lang=0;a.theme=b.theme=0;a.alwaysOnTop=b.alwaysOnTop=0;a.skipDeleteConfirm=b.skipDeleteConfirm=0;
 a.closeTray=b.closeTray=0;a.startTray=b.startTray=0;a.startWithWindows=b.startWithWindows=0;a.adminWindows=b.adminWindows=0;
 a.trailColor=b.trailColor=0;a.trailWidth=b.trailWidth=0;a.indicatorSeconds=b.indicatorSeconds=0;
 a.updateMode=b.updateMode=0;a.updateLastCheck=b.updateLastCheck=0;
 a.ignoredUpdateMajor=b.ignoredUpdateMajor=0;a.ignoredUpdateMinor=b.ignoredUpdateMinor=0;a.ignoredUpdatePatch=b.ignoredUpdatePatch=0;
 for(int i=0;i<c.ng;i++)if(!sameRuntimeGesture(c.g[i],r.g[i]))return false;
 for(int i=0;i<c.na;i++)if(!sameRuntimeRule(c.a[i],r.a[i]))return false;for(int i=0;i<c.ne;i++)if(!sameRuntimeRule(c.e[i],r.e[i]))return false;
 return !memcmp(&a,&b,sizeof(a))&&
  (!c.nb||!memcmp(c.blocks.p,r.blocks,(up)c.nb*sizeof(GlobalBlock)));
}
// Editor Test executes just the selected gesture; do not clone unrelated records.
static inline Snapshot* buildTestSnapshot(const Config& c,const Gesture& edit){
 if(!c.validCounts()||!validSamples(edit)||edit.steps<0||edit.steps>MAXA)return nullptr;
 auto* s=(Snapshot*)allocRaw(sizeof(Snapshot)+sizeof(RuntimeGesture)+(up)edit.count*sizeof(P)*N+(up)edit.steps*sizeof(RuntimeAction));if(!s)return nullptr;
 memset(s,0,sizeof(Snapshot));s->refs=1;static_cast<ConfigScalars&>(s->c)=c;
 s->c.ng=1;s->c.na=s->c.ne=s->c.nb=0;s->c.blocks=nullptr;s->c.g=(RuntimeGesture*)(s+1);s->c.a=s->c.e=(Rule*)(s->c.g+1);
 auto* samples=reinterpret_cast<P(*)[N]>(s->c.g+1);auto* actions=reinterpret_cast<RuntimeAction*>(samples+edit.count);copyRuntimeGesture(s->c.g[0],edit,samples,actions);s->c.g[0].enabled=1;s->c.g[0].profile=0;return s;
}
struct Target{HWND hwnd;DWORD pid;W exe[520],cls[128],title[256];HWND child;int x,y,hasPoint,inputSafety;};
static inline Target target(HWND h){Target t{};t.child=h;t.hwnd=GetAncestor(h,2);if(!t.hwnd)t.hwnd=h;if(!t.hwnd)return t;GetWindowThreadProcessId(t.hwnd,&t.pid);H p=OpenProcess(0x1000,0,t.pid);if(p){DWORD n=520;QueryFullProcessImageNameW(p,0,t.exe,&n);CloseHandle(p);}GetClassNameW(t.hwnd,t.cls,128);GetWindowTextW(t.hwnd,t.title,256);return t;}
static inline bool matchfield(const W*s,const W*p){return !*p||mgregex::test(s,p);}
static inline bool matches(const Rule&r,const Target&t){return r.enabled&&(*r.exe||*r.cls||*r.title||*r.path)&&(!*r.exe||mgregex::executableTest(t.exe,r.exe))&&matchfield(t.exe,r.path)&&matchfield(t.cls,r.cls)&&matchfield(t.title,r.title);}
// Editor-only conservative overlap check. Exact criteria can prove disjointness;
// two nonliteral criteria may overlap. Runtime matching is always exact.
static inline bool literalRulePattern(const W*p){return *p&&!mgregex::is(p)&&!contains(p,L"*")&&!contains(p,L"?");}
static inline bool pathLikeRule(const W*p){return contains(p,L"\\")||contains(p,L"/");}
static inline bool possibleFieldOverlap(const W*a,const W*b){if(!*a||!*b)return true;if(literalRulePattern(a))return mgregex::test(a,b);if(literalRulePattern(b))return mgregex::test(b,a);return true;}
static inline bool executableMatchesRule(const Rule&r,const W*path){return (!*r.exe||mgregex::executableTest(path,r.exe))&&matchfield(path,r.path);}
static inline const W* exactRulePath(const Rule&r){if(literalRulePattern(r.path))return r.path;if(literalRulePattern(r.exe)&&pathLikeRule(r.exe))return r.exe;return nullptr;}
static inline bool possibleRuleOverlap(const Rule&a,const Rule&b){
 if(!possibleFieldOverlap(a.cls,b.cls)||!possibleFieldOverlap(a.title,b.title))return false;
 const W*pa=exactRulePath(a),*pb=exactRulePath(b);
 if(pa)return executableMatchesRule(a,pa)&&executableMatchesRule(b,pa);
 if(pb)return executableMatchesRule(a,pb)&&executableMatchesRule(b,pb);
 if(!possibleFieldOverlap(a.path,b.path))return false;
 // Basename-only glob rules can be compared with an exact executable name.
 // Path-aware and regex patterns may match the full path instead: warn conservatively.
 if(*a.exe&&*b.exe&&!mgregex::is(a.exe)&&!mgregex::is(b.exe)&&!pathLikeRule(a.exe)&&!pathLikeRule(b.exe))return possibleFieldOverlap(a.exe,b.exe);
 return true;
}
static inline bool exclusionNeedsWarning(const Rule&next,const Rule*previous){return next.enabled&&(!previous||!previous->enabled||previous->mode!=next.mode||!eq(previous->exe,next.exe)||!eq(previous->path,next.path)||!eq(previous->cls,next.cls)||!eq(previous->title,next.title));}
static inline bool validExclusionIndex(const Config&c,int i){return i>=0&&i<c.ne;}
static inline bool removeExclusionAt(Config&c,int i){if(!validExclusionIndex(c,i))return false;for(int j=i;j+1<c.ne;j++)c.e[j]=c.e[j+1];--c.ne;return true;}
template<class C> static inline int profile(const C&c,const Target&t){for(int i=0;i<c.na;i++)if(matches(c.a[i],t))return c.a[i].id;return 0;}
template<class C> static inline bool inherits(const C&c,int id){for(int i=0;i<c.na;i++)if(c.a[i].id==id)return c.a[i].inherit;return true;}
template<class C> static inline bool excluded(const C&c,const Target&t,int type){for(int i=0;i<c.ne;i++)if((c.e[i].mode==0||c.e[i].mode==type)&&matches(c.e[i],t))return true;return false;}
static inline bool preparedMatch(const Rule& r,const Target& t,const PreparedRule* p){
 if(!p)return matches(r,t);
 auto test=[&](int i,const W* text,const W* pattern){return !*pattern||(p->fields[i]?p->fields[i]->match(text):mgregex::test(text,pattern));};
 return r.enabled&&(*r.exe||*r.cls||*r.title||*r.path)&&
  (!*r.exe||(p->fields[0]?(p->fields[0]->match(t.exe)||p->fields[0]->match(basename(t.exe))):mgregex::executableTest(t.exe,r.exe)))&&
  test(1,t.exe,r.path)&&test(2,t.cls,r.cls)&&test(3,t.title,r.title);
}
static inline int profile(const RuntimeConfig& c,const Target& t){for(int i=0;i<c.na;i++)if(preparedMatch(c.a[i],t,c.prepared?c.prepared+i:nullptr))return c.a[i].id;return 0;}
static inline unsigned exclusionMask(const RuntimeConfig& c,const Target& t,unsigned requested){
 unsigned found=0;if(!requested)return 0;
 for(int i=0;i<c.ne;i++){int mode=c.e[i].mode;unsigned relevant=mode==0?requested:mode>0&&mode<32?(requested&(1u<<mode)):0;
  if((relevant&~found)&&preparedMatch(c.e[i],t,c.prepared?c.prepared+(up)c.na+i:nullptr)){found|=relevant;if(found==requested)break;}
 }return found;
}
static inline bool excluded(const RuntimeConfig& c,const Target& t,int type){if(type<=0||type>=32){for(int i=0;i<c.ne;i++)if((c.e[i].mode==0||c.e[i].mode==type)&&preparedMatch(c.e[i],t,c.prepared?c.prepared+(up)c.na+i:nullptr))return true;return false;}return exclusionMask(c,t,1u<<type)!=0;}
// Application-wide exclusions use stable IDs and heap-backed storage.
template<class C> static inline bool blockedGlobal(const C& c,int pr,int id){if(!pr)return false;for(int i=0;i<c.nb;i++)if(c.blocks[i].profile==pr&&c.blocks[i].gesture==id)return true;return false;}
static inline bool blockedGlobal(const RuntimeConfig& c,int pr,int id){
 if(!pr)return false;if(!c.sortedBlocks){for(int i=0;i<c.nb;i++)if(c.blocks[i].profile==pr&&c.blocks[i].gesture==id)return true;return false;}
 int lo=0,hi=c.nb;while(lo<hi){int m=lo+(hi-lo)/2;const auto& b=c.sortedBlocks[m];if(b.profile<pr||(b.profile==pr&&b.gesture<id))lo=m+1;else hi=m;}
 return lo<c.nb&&c.sortedBlocks[lo].profile==pr&&c.sortedBlocks[lo].gesture==id;
}
template<class C,class G> static inline bool scopeEligible(const C&c,const G&g,int pr){return g.profile==pr||(g.profile==0&&inherits(c,pr)&&!blockedGlobal(c,pr,g.id));}
static inline bool globalExists(const Config&c,int id){if(id<=0)return false;for(int i=0;i<c.ng;i++)if(c.g[i].id==id&&c.g[i].profile==0)return true;return false;}
static inline bool appExists(const Config&c,int id){if(id<=0)return false;for(int i=0;i<c.na;i++)if(c.a[i].id==id)return true;return false;}
static inline bool addGlobalBlock(Config&c,int pr,int id){if(blockedGlobal(c,pr,id))return true;if(!reserveMore(c.blocks,c.nb))return false;c.blocks[c.nb++]={pr,id};return true;}
static inline void removeGlobalBlocks(Config&c,int pr,int id){int n=0;for(int i=0;i<c.nb;i++){auto b=c.blocks[i];if((pr&&b.profile==pr)||(id&&b.gesture==id))continue;c.blocks[n++]=b;}c.nb=n;}
static inline bool replaceGlobalBlocks(Config&c,int pr,const int* ids,int count){if(!reserveMore(c.blocks,c.nb,count))return false;removeGlobalBlocks(c,pr,0);for(int i=0;i<count;i++)if(globalExists(c,ids[i])&&!addGlobalBlock(c,pr,ids[i]))return false;return true;}
static inline bool migrateGlobalBlocks(Config&c){int n=0;for(int i=0;i<c.nb;i++){auto b=c.blocks[i];if(!appExists(c,b.profile)||!globalExists(c,b.gesture))continue;bool duplicate=false;for(int j=0;j<n;j++)if(c.blocks[j].profile==b.profile&&c.blocks[j].gesture==b.gesture){duplicate=true;break;}if(!duplicate)c.blocks[n++]=b;}c.nb=n;for(int i=0;i<c.ng;i++){auto&g=c.g[i];if(g.profile&&appExists(c,g.profile)&&globalExists(c,g.preventGlobal)&&!addGlobalBlock(c,g.profile,g.preventGlobal))return false;g.preventGlobal=0;}return true;}
static inline void initgesture(Gesture&g,int id,int p){g=Gesture{};g.id=id;g.profile=p;g.enabled=1;g.button=0;g.sensitivity=75;g.steps=1;cp(g.name,L"New gesture",96);}
static inline void preset(Gesture&g,const P*p,int n){g.count=g.samples.reserve(1)&&normalize(p,n,g.samples.write(0))?1:0;}
static inline void defaults(Config&c){c.clear();c.indicatorSeconds=4;c.version=2;c.layoutRevision=1;c.sensitivity=75;c.enabled=1;c.button=2;c.threshold=6;c.overlay=1;c.trailColor=-1;c.trailWidth=3;c.taskbarGestures=1;c.closeTray=1;c.nextid=1;const W* names[]={L"Maximize window",L"Minimize window",L"Browser back",L"Browser forward",L"Close window",L"Show desktop"};P p[6][3]={{{0,100},{0,0},{0,0}},{{0,0},{0,100},{0,100}},{{100,0},{0,0},{0,0}},{{0,0},{100,0},{100,0}},{{0,0},{100,100},{100,100}},{{0,0},{0,100},{0,0}}};int a[]={1,2,8,9,3,13};if(!c.g.reserve(6))return;for(int i=0;i<6;i++){auto&g=c.g[c.ng++];initgesture(g,c.nextid++,0);cp(g.name,names[i],96);preset(g,p[i],i==5?3:2);g.actions[0].type=a[i];}}

static inline int categoryIndex(const Config&c,int profile,const W*name){for(int i=0;i<c.nc;i++)if(c.categories[i].profile==profile&&eq(c.categories[i].name,name))return i;return -1;}
static inline int ensureCategory(Config&c,int profile,const W*name){if(!*name)return -1;int i=categoryIndex(c,profile,name);if(i>=0)return i;if(!reserveMore(c.categories,c.nc))return -1;i=c.nc++;c.categories[i]={};c.categories[i].profile=profile;cp(c.categories[i].name,name,96);return i;}

static inline bool sameShape(const P*a,const P*b){for(int i=0;i<N;i++)if(a[i].x!=b[i].x||a[i].y!=b[i].y)return false;return true;}
// Only competing bindings at the same resolution priority conflict. Global/application overrides remain legal.
struct Conflict{int other=-1,ownShape=-1,otherShape=-1,kind=0;};
// Drawn shapes are ranked at runtime, never treated as duplicate bindings.
static inline Conflict pairConflict(const Config&c,const Gesture&g,const Gesture&o,int i){if(!g.enabled||!g.steps||!o.enabled||!o.steps||o.profile!=g.profile)return {};if(g.hotkey&&g.hotkey==o.hotkey&&g.hotmods==o.hotmods)return {i,-1,-1,1};if(g.trigger!=o.trigger||g.trigger==8||g.mods!=o.mods||activationButton(c,g)!=activationButton(c,o))return {};if(g.trigger)return {i,-1,-1,2};return {};}
static inline Conflict bindingConflict(const Config&c,const Gesture&g,int ignore){if(!g.enabled||!g.steps||(!g.hotkey&&(!g.trigger||g.trigger==8)))return {};for(int i=0;i<c.ng;i++){if(i==ignore)continue;auto f=pairConflict(c,g,c.g[i],i);if(f.other>=0)return f;}return {};}
static inline bool removeBinding(Gesture&g,Conflict f){if(f.kind==1){g.hotkey=g.hotmods=0;if(g.trigger==8||(!g.trigger&&!g.count))g.enabled=0;}else if(f.kind==2){g.trigger=8;if(!g.hotkey)g.enabled=0;}else if(f.kind==3&&f.otherShape>=0&&f.otherShape<g.count){if(!g.samples.reserve(g.count))return false;for(int i=f.otherShape;i<g.count-1;i++)memcpy(g.samples.write(i),g.samples[i+1],sizeof(g.samples[i]));g.count--;if(!g.count&&!g.hotkey)g.enabled=0;}return true;}

// Copy all action and binding data, but never introduce an active conflict.
static inline int pasteGesture(Config& c,const Gesture& source,int profile,int category,bool& disabled){
 disabled=false;if(category<-1||category>=c.nc||(category>=0&&c.categories[category].profile!=profile))return -1;
 Gesture g=source;g.id=c.nextid;g.profile=profile;g.preventGlobal=0;cp(g.folder,category>=0?c.categories[category].name:L"",96);
 if(g.enabled&&bindingConflict(c,g,-1).other>=0){g.enabled=0;disabled=true;}
 if(!reserveMore(c.g,c.ng)||c.nextid>=0x7fffffff)return -1;int i=c.ng++;c.nextid++;c.g[i]=g;return i;
}
