#pragma once
// Headless regression checks for the behavior-preserving performance work.
// Run with --performance-self-test; no hooks, tray icon, configuration writes
// or external-window actions are started.
namespace mgperf {
static inline bool referenceNormalize(const P*p,int n,P*out){
 if(n<2||n>maxDrawingPoints)return false;
 double total=0;for(int i=1;i<n;i++)total+=arcDistance(p[i-1],p[i]);if(total<8*minSegmentPx)return false;
 struct Precise{double x,y;};Precise points[N];
 int j=1;double run=0,d=arcDistance(p[0],p[1]);
 for(int k=0;k<N;k++){
  // Euclidean arc length, kept in double precision until storage.
  double target=total*k;
  while(j<n-1&&(run+d)*(N-1)<target){run+=d;++j;d=arcDistance(p[j-1],p[j]);}
  double t=d?(double)(target-run*(N-1))/((double)d*(N-1)):1.0;
  if(t<0)t=0;if(t>1)t=1;
  points[k]={p[j-1].x+((double)p[j].x-p[j-1].x)*t,p[j-1].y+((double)p[j].y-p[j-1].y)*t};
 }
 double minx=points[0].x,maxx=minx,miny=points[0].y,maxy=miny;
 for(int i=1;i<N;i++){auto q=points[i];if(q.x<minx)minx=q.x;if(q.x>maxx)maxx=q.x;if(q.y<miny)miny=q.y;if(q.y>maxy)maxy=q.y;}
 double w=maxx-minx,h=maxy-miny,scale=w>h?w:h;if(scale<=0)return false;
 for(int i=0;i<N;i++)out[i]={nearestInt(((points[i].x-minx)-w/2)*1024/scale),nearestInt(((points[i].y-miny)-h/2)*1024/scale)};
 return true;
}

static u32 random(u32& seed){seed=seed*1664525u+1013904223u;return seed;}
static bool normalization(){
 u32 seed=1;P input[maxDrawingPoints],a[N],b[N];
 for(int i=0;i<256;i++){int n=2+(int)(random(seed)%(maxDrawingPoints-1));input[0]={0,0};
  for(int j=1;j<n;j++){int x=(int)(random(seed)%41)-20,y=(int)(random(seed)%41)-20;input[j]={input[j-1].x+x,input[j-1].y+y};}
  bool x=referenceNormalize(input,n,a),y=normalize(input,n,b);if(x!=y||(x&&memcmp(a,b,sizeof(a))))return false;
 }return true;
}
static bool regex(){
 const W* patterns[]={L"re:^chrome[.]exe$",L"re:(foo|bar)+$",L"re:[^0-9]+",L"re:^\\w+\\s\\d+$",L"re:ab?c*",L"re:^(a|b)*$",L"re:[",L"re:("};
 const W* subjects[]={L"",L"chrome.exe",L"CHROME.EXE",L"foobar",L"123",L"Alpha 42",L"abcc",L"bbb",L"no match"};
 for(auto* pattern:patterns){auto* program=mgregex::prepare(pattern);for(auto* subject:subjects){bool want=mgregex::test(subject,pattern),got=program&&program->match(subject);if(want!=got){freep(program);return false;}}freep(program);}
 return true;
}
static bool runtime(){
 Config c;c.enabled=1;c.button=2;c.sensitivity=75;c.ng=32;c.na=2;c.ne=3;c.nb=9;
 if(!c.g.reserve(c.ng)||!c.a.reserve(c.na)||!c.e.reserve(c.ne)||!c.blocks.reserve(c.nb))return false;
 for(int i=0;i<c.ng;i++){auto&g=c.g[i];initgesture(g,i+1,i%3==0?1:i%5==0?2:0);g.button=1+i%5;g.mods=i%4;g.trigger=i%8;g.steps=1+i%MAXA;
  g.hotkey=i%4==0?'A'+i%26:0;g.hotmods=i%4;g.count=g.trigger==0?1+i%128:0;if(!g.samples.reserve(g.count))return false;
  for(int k=0;k<g.count;k++){P points[3]={{0,0},{80+k,10-i},{80+k+(i%2?40:-40),80+i}};if(!normalize(points,3,g.samples.write(k)))return false;}
  for(int k=0;k<g.steps;k++){g.actions[k].type=0;cp(g.actions[k].arg,L"Ctrl+VK65",256);}
 }
 c.a[0]={};c.a[0].id=1;c.a[0].enabled=c.a[0].inherit=1;cp(c.a[0].exe,L"re:^chrome[.]exe$",260);
 c.a[1]={};c.a[1].id=2;c.a[1].enabled=1;cp(c.a[1].exe,L"other.exe",260);
 for(int i=0;i<c.ne;i++){c.e[i]={};c.e[i].enabled=1;c.e[i].mode=i+1;cp(c.e[i].title,i==0?L"re:^blocked":i==1?L"hotkey blocked":L"rocker blocked",128);}
 for(int i=0;i<c.nb;i++)c.blocks[i]={1,1+i};
 auto* snap=buildSnapshot(c);if(!snap)return false;
 auto check=[&](){
  if(!sameRuntimeConfig(c,*snap)||!snap->index||!snap->c.prepared||!snap->c.sortedBlocks)return false;
  if(snap->c.g[0].actions[0].key!=65||snap->c.g[0].actions[0].mods!=2)return false;
  RuntimeAction prepared{};Act program{};program.type=22;cp(program.arg,L"test.exe|--argument",256);prepareAction(prepared,program);if(prepared.separator!=8)return false;
  cp(c.g[0].folder,L"editor folder",96);c.a[0].uiOrder=7;cp(c.a[0].folder,L"editor folder",96);if(!sameRuntimeConfig(c,*snap))return false;
  c.winx=200;c.winy=100;c.actionWindowWidth=720;c.actionWindowHeight=650;c.actionWindowX=-900;c.actionWindowY=120;c.actionWindowPositionSaved=1;if(!sameRuntimeConfig(c,*snap))return false;
  ++c.g[0].actions[0].type;bool changed=!sameRuntimeConfig(c,*snap);--c.g[0].actions[0].type;if(!changed)return false;
  for(int pr=0;pr<3;pr++)for(int id=0;id<40;id++)if(blockedGlobal(c,pr,id)!=blockedGlobal(snap->c,pr,id))return false;
  Target t{};P points[N];memcpy(points,c.g[0].samples[0],sizeof(points));
  Job j{};j.s=snap;j.p=points;j.n=N;
  auto equivalent=[&](){int a=0,b=0,ca=0,cb=0,oa=0,ob=0,xa=-1,xb=-1;
   int first=choose(j,a,&ca,&oa,&xa);auto* index=snap->index;snap->index=nullptr;
   int second=choose(j,b,&cb,&ob,&xb);snap->index=index;
   return first==second&&a==b&&ca==cb&&oa==ob&&xa==xb;
  };
  const W* exe[]={L"C:\\Program Files\\chrome.exe",L"other.exe",L"unmatched.exe"};
  const W* title[]={L"normal",L"blocked document",L"hotkey blocked",L"rocker blocked"};
  for(auto* path:exe)for(auto* name:title){cp(t.exe,path,520);cp(t.title,name,256);j.t=t;
   if(profile(c,t)!=profile(snap->c,t))return false;
   for(int type=1;type<=4;type++)if(excluded(c,t,type)!=excluded(snap->c,t,type))return false;
   for(int button=1;button<=5;button++)for(int mod=0;mod<4;mod++)for(int trigger=0;trigger<8;trigger++){j.button=button;j.mods=mod;j.trigger=trigger;j.hotkey=0;if(!equivalent())return false;}
   for(int key='A';key<='Z';key++){j.hotkey=key;j.mods=0;j.trigger=0;j.button=0;if(!equivalent())return false;}
  }
  auto* next=buildSnapshot(c,snap);if(!next)return false;bool ok=sameRuntimeConfig(c,*next);
  for(int i=0;i<c.ng&&ok;i++){const auto& g=snap->c.g[i];if(!g.enabled||g.trigger||!g.steps)continue;for(int k=0;k<g.count;k++){const auto&a=snap->angular[snap->angularOffsets[i]+k];const auto&b=next->angular[next->angularOffsets[i]+k];if(a.valid!=b.valid||a.closedness!=b.closedness||memcmp(a.ux,b.ux,sizeof(a.ux))||memcmp(a.uy,b.uy,sizeof(a.uy)))ok=false;}}
  release(next);return ok;
 };
 bool ok=check();release(snap);return ok;
}
static bool raster(){
 constexpr int w=37,h=29,scale=8,sw=w*scale,sh=h*scale,band=5;
 u32 full[sw*sh],tile[sw*band*scale],lo1[w*h],lo2[w*h],seed=9;
 for(int trial=0;trial<32;trial++){DWORD fg=random(seed)&0xffffff,bg=random(seed)&0xffffff;POINT points[12];
  for(auto& p:points)p={(int)(random(seed)%sw),(int)(random(seed)%sh)};
  float radius=4.0f+(float)(random(seed)%12);std::fill_n(full,sw*sh,bg);
  aaPolylineToSurface(full,sw,sh,points,12,radius,fg);
  aaFillTri(full,sw,sh,(float)points[9].x,(float)points[9].y,(float)points[10].x,(float)points[10].y,(float)points[11].x,(float)points[11].y,fg);
  aaDownsample(lo1,w,h,full,scale);
  for(int y=0;y<h;y+=band){int rows=minn(band,h-y),height=rows*scale;std::fill_n(tile,sw*height,bg);
   aaPolylineToSurface(tile,sw,height,points,12,radius,fg,y*scale);
   aaFillTri(tile,sw,height,(float)points[9].x,(float)points[9].y,(float)points[10].x,(float)points[10].y,(float)points[11].x,(float)points[11].y,fg,y*scale);
   aaDownsample(lo2+y*w,w,rows,tile,scale);
  }if(memcmp(lo1,lo2,sizeof(lo1)))return false;
 }return true;
}
static bool trailGrowth(){
 constexpr int size=128;u32 before[64*64]{},expanded[size*size]{},reference[size*size]{};
 P points[]={{-20,-20},{10,12},{-3,22},{50,47},{-55,-50}};
 TrailBounds a{-32,-32,64,64},b{-64,-64,size,size};
 for(int width=1;width<=24;width++){memset(before,0,sizeof(before));memset(expanded,0,sizeof(expanded));memset(reference,0,sizeof(reference));
  TrailStamp stamp;rasterTrail(before,a,points,3,width,0x5388cc,&stamp);
  // Only test old bounds that actually contained the complete old stroke.
  if(!trailContains(a,trailBounds(points,3,width)))continue;
  if(!copyTrailPixels(expanded,b,before,a))return false;
  rasterTrail(expanded,b,points+2,3,width,0x5388cc,&stamp);
  rasterTrail(reference,b,points,5,width,0x5388cc,&stamp);
  if(memcmp(expanded,reference,sizeof(expanded)))return false;
 }return true;
}
static bool json(){
 char* b=(char*)allocRaw(configInitial);if(!b)return false;Writer w{b,0,configInitial,true};
 w.str(L"a\\b\"c\n\r\t\x0001");const char expected[]="\"a\\\\b\\\"c\\n\\r\\t \"";
 bool ok=w.ok&&w.n==(int)sizeof(expected)-1&&!memcmp(w.p,expected,sizeof(expected)-1);freep(w.p);
 // Verify \uXXXX and surrogate-pair decoding for externally edited JSON.
 const char uni[]="\"A\\u00e3\\uD83D\\uDE00\"";
 Reader r{uni,uni+sizeof(uni)-1};W decoded[32]{};r.str(decoded,32);
 ok=ok&&r.ok&&decoded[0]==L'A'&&decoded[1]==0x00e3&&decoded[2]==0xD83D&&decoded[3]==0xDE00&&decoded[4]==0;
 return ok;
}
// Test registration and runtime packing without changing Explorer settings.
static bool nativeExplorerActions(){
 Gesture g{};
 for(int type: {TOGGLE_HIDDEN_FILES_ACTION,TOGGLE_ALL_HIDDEN_FILES_ACTION,REFRESH_EXPLORER_ACTION}){
  Act a{};a.type=type;int index=g.steps;
  if(commitAction(g,-1,a)!=index||g.steps!=index+1||actionGroup(type)!=1||retiredAction(type))return false;
  RuntimeAction packed{};prepareAction(packed,g.actions[index]);
  if(packed.type!=type||defs[type].vk!=0||*defs[type].hint)return false;
  for(int lang=0;lang<6;++lang)if(!*defs[type].name[lang])return false;
 }
 return g.steps==3;
}
// A near local match must beat an exact inherited global shape, including
// when diagnostic comparison is enabled. Global fallback, explicit blocks,
// disabled inheritance and unmatched applications retain their semantics.
static bool localGesturePriority(){
 Config c;c.enabled=1;c.button=2;c.sensitivity=75;c.ng=2;c.na=1;
 if(!c.g.reserve(2)||!c.a.reserve(1)||!c.blocks.reserve(1))return false;
 c.a[0]={};c.a[0].id=1;c.a[0].enabled=c.a[0].inherit=1;cp(c.a[0].exe,L"brave.exe",260);
 initgesture(c.g[0],10,0);initgesture(c.g[1],20,1);
 P upShape[]={{0,100},{0,0}},slanted[]={{0,100},{10,0}},opposite[]={{0,0},{0,100}};
 for(int i=0;i<2;++i){c.g[i].count=1;if(!c.g[i].samples.reserve(1))return false;c.g[i].actions[0].type=i?10:2;}
 if(!normalize(upShape,2,c.g[0].samples.write(0))||!normalize(slanted,2,c.g[1].samples.write(0)))return false;
 auto check=[&](const W* exe,int expected,bool compareScores=false){
  auto* snap=buildSnapshot(c);if(!snap)return false;
  Job j{};j.s=snap;j.button=2;j.p=upShape;j.n=2;cp(j.t.exe,exe,520);
  int q=0,qd=0;MatchTrace trace{};
  int a=choose(j,q),b=choose(j,qd,nullptr,nullptr,nullptr,&trace);
  auto* index=snap->index;snap->index=nullptr;int plain=choose(j,q);snap->index=index;
  bool ok=a==expected&&b==expected&&plain==expected&&q==qd;
  if(compareScores)ok=ok&&trace.profileId==1&&trace.localId==20&&trace.globalId==10&&trace.localScore>=75&&trace.localScore<trace.globalScore&&trace.globalScore==100;
  release(snap);return ok;
 };
 if(!check(L"brave.exe",1,true)||!check(L"other.exe",0))return false;
 if(!normalize(opposite,2,c.g[1].samples.write(0))||!check(L"brave.exe",0))return false;
 c.nb=1;c.blocks[0]={1,10};if(!check(L"brave.exe",-1))return false;
 c.nb=0;c.a[0].inherit=0;if(!check(L"brave.exe",-1))return false;
 return normalize(slanted,2,c.g[1].samples.write(0))&&check(L"brave.exe",1);
}
static bool centeredShapePreview(){
 const P shape[]={{-1900,110},{-1700,310},{-1500,110}};
 P translated[3],a[3],b[3];for(int i=0;i<3;i++)translated[i]={shape[i].x+5200,shape[i].y-900};
 if(!centerDrawingPreview(shape,3,a,200,140,16)||!centerDrawingPreview(translated,3,b,200,140,16)||memcmp(a,b,sizeof(a)))return false;
 if(a[0].x!=16||a[2].x!=184||a[0].y!=28||a[1].y!=112)return false;
 P vertical[]={{500,-500},{500,500}};P line[2];
 if(!centerDrawingPreview(vertical,2,line,200,140,16)||line[0].x!=100||line[1].x!=100||line[0].y!=16||line[1].y!=124)return false;
 P small[]={{10,10},{30,20}};if(!centerDrawingPreview(small,2,line,200,140,16)||line[0].x!=90||line[1].x!=110||line[0].y!=65||line[1].y!=75)return false;
 return true;
}
// Verify all reorder permutations, including an expanded category block.
static bool animatedListSlots(){
 for(int n=1;n<=24;++n)for(int first=0;first<n;++first)for(int span=1;span<=n-first;++span)for(int dest=0;dest<=n-span;++dest){
  bool seen[24]{};int previous=-1;
  for(int row=0;row<n;++row){
   int slot=dragSlot(row,first,span,dest);
   if(slot<0||slot>=n||seen[slot])return false;seen[slot]=true;
   if(row>=first&&row<first+span){if(slot!=dest+row-first)return false;}
   else{if(slot<=previous||slot>=dest&&slot<dest+span)return false;previous=slot;}
   if(first==dest&&slot!=row)return false;
  }
 }
 return true;
}
static bool incompleteGestureInput(){
 Config c;c.enabled=1;c.button=2;c.ng=1;c.sensitivity=75;
 if(!c.g.reserve(1))return false;
 auto& g=c.g[0];initgesture(g,1,0);g.button=2;g.trigger=1;g.hotkey='T';g.hotmods=0;g.steps=0;
 auto*s=buildSnapshot(c);if(!s)return false;
 bool ok=!s->mouseWanted&&!s->keyWanted&&!s->buttons[2][0]&&!s->keys['T'];release(s);
 g.steps=1;g.actions[0].type=2;s=buildSnapshot(c);if(!s)return false;
 ok=ok&&s->mouseWanted&&s->keyWanted&&(s->buttons[2][0]&(1<<1))&&s->keys['T'];release(s);return ok;
}
static int manyShapesStage=1;
static bool manyShapes(){
 manyShapesStage=1;
 Config c;c.enabled=1;c.button=2;c.sensitivity=75;c.ng=1;
 if(!c.g.reserve(1))return false;
 auto& g=c.g[0];initgesture(g,1,0);g.button=2;g.actions[0].type=2;
 constexpr int count=257;P down[]={{0,0},{0,100}},upShape[]={{0,100},{0,0}};
 for(int i=0;i<count;++i){
  if(!g.samples.reserve(i+1)||!normalize(i==count-1?upShape:down,2,g.samples.write(i)))return false;++g.count;
 }
 manyShapesStage=2;
 Config copied;if(!copied.copyFrom(c)||!sameEditorGesture(copied.g[0],g))return false;
 manyShapesStage=3;
 if(!copied.g[0].samples.reserve(count)||!normalize(down,2,copied.g[0].samples.write(count-1)))return false;
 if(sameSamples(copied.g[0],g)||sameShape(g.samples[count-1],g.samples[count-2]))return false;
 manyShapesStage=4;
 auto*s=buildSnapshot(c);if(!s)return false;
 Job j{};j.s=s;j.button=2;j.p=upShape;j.n=2;int q=0;bool ok=s->c.g[0].count==count&&choose(j,q)==0&&q==100&&sameRuntimeGesture(g,s->c.g[0]);release(s);if(!ok)return false;
 manyShapesStage=5;
 // Import the existing JSON sample format without truncating at 16 or 64.
 char* b=(char*)allocRaw(configInitial);if(!b)return false;Writer w{b,0,configInitial,true};
 w.raw("{\"samples\":[");for(int i=0;i<count;++i){if(i)w.ch(',');w.ch('[');for(int k=0;k<N;++k){if(k)w.ch(',');w.integer(g.samples[i][k].x);w.ch(',');w.integer(g.samples[i][k].y);}w.ch(']');}w.raw("]}");
 Gesture decoded{};if(w.ok){Reader r{w.p,w.p+w.n};readGesture(r,decoded);ok=ok&&r.ok&&sameSamples(g,decoded);}else ok=false;freep(w.p);if(!ok)return false;
 manyShapesStage=6;
 auto grid=mgcards::scrollable(350,170,count,3,4,82,72,10000);
 if(grid.maxScroll()<=0||grid.scroll!=grid.maxScroll()||grid.end()!=count)return false;
 auto cell=grid.card(count-1);if(grid.hit((cell.left+cell.right)/2,(cell.top+cell.bottom)/2)!=count-1)return false;
 manyShapesStage=7;
 auto selection=mgcards::range(count,20,count-1);if(!mgcards::selected(selection,256)||mgcards::selected(selection,19))return false;
 auto toggled=mgcards::click(selection,count,20,256,true,false);return ok&&!mgcards::selected(toggled,256)&&mgcards::selected(toggled,128);
}
// A distinct exit code identifies the failed assertion group. No checks are skipped.
// Deterministic equivalence checks: no wall-clock thresholds or flaky timings.
static bool angularPruning(){
 u32 seed=0x5ca19u;
 auto randAngle=[&](){return (double)(random(seed)>>8)/16777215.0*(2*mgangular::pi)-mgangular::pi;};
 auto makeSig=[&](mgangular::Signature& s,const mgangular::Signature* base,double jitter){
  s={};s.valid=true;
  for(int i=0;i<mgangular::segments;++i){
   double a=base?std::atan2((double)base->uy[i],(double)base->ux[i])+randAngle()*jitter:randAngle();
   s.ux[i]=(float)std::cos(a);s.uy[i]=(float)std::sin(a);
  }
  s.closedness=(float)((random(seed)&1023)/1023.0);
  mgangular::buildEnvelope(s);
 };
 for(int trial=0;trial<512;++trial){
  mgangular::Signature a{},b{};
  makeSig(a,nullptr,0.0);makeSig(b,trial%2?nullptr:&a,0.03);
  const double want=mgangular::similarity(a,b);
  const double floors[]={-1,50,75,89.999,90,95,99,100,want,std::nextafter(want,0.0),std::nextafter(want,101.0)};
  for(double floor:floors){double got=mgangular::similarityAbove(a,b,floor);if(got!=want&&!(got==-1&&want<=floor+1e-6))return false;}
  mgangular::Signature invalid{};if(mgangular::similarityAbove(a,invalid,95)!=-1)return false;
 }
 // Verify the exact best score for entire sets of alternatives, not only
 // individual comparisons. Include both near matches and unrelated shapes.
 for(int trial=0;trial<64;++trial){
  mgangular::Signature input{};makeSig(input,nullptr,0.0);
  double reference=-1,fast=-1;
  for(int k=0;k<257;++k){mgangular::Signature candidate{};
   makeSig(candidate,k%7?nullptr:&input,0.02);
   double old=mgangular::similarity(input,candidate),now=mgangular::similarityAbove(input,candidate,fast);
   if(old>reference)reference=old;if(now>fast)fast=now;
   if(reference!=fast)return false;
  }
 }
 // Verify DTW proportion elasticity (70/30 L matches 50/50 L strongly),
 // bounded wrist-tilt tolerance (~10 deg), hook trimming, and suffix rejection.
 P l50[]={{0,0},{0,100},{100,100}},l70[]={{0,0},{0,140},{60,140}},rightOnly[]={{0,0},{100,0}},downOnly[]={{0,0},{0,100}};
 P rightTilted[]={{0,0},{100,18}}; // ~10.2 deg tilt
 P rightHooked[]={{0,6},{0,0},{30,0},{60,0},{90,0},{120,0},{150,0},{150,6}}; // tiny start/end click hooks
 P rightBadSuffix[]={{0,0},{75,0},{75,25}}; // 25% wrong 90-deg suffix
 auto sL50=mgangular::signature(l50,3),sL70=mgangular::signature(l70,3),sRight=mgangular::signature(rightOnly,2),sDown=mgangular::signature(downOnly,2);
 if(mgangular::similarity(sL50,sL70)<92.0)return false;
 if(mgangular::similarity(sRight,sDown)>50.0)return false;
 if(mgangular::similarity(sRight,mgangular::signature(rightTilted,2))<95.0)return false;
 if(mgangular::similarity(sRight,mgangular::signature(rightHooked,8))<97.0)return false;
 if(mgangular::similarity(sRight,mgangular::signature(rightBadSuffix,3))>82.0)return false;
 // Verify fixed clockwise vs counter-clockwise circle templates are well separated.
 P cw[N],ccw[N];
 if(!templatePoints(2236,cw)||!templatePoints(2237,ccw))return false;
 if(mgangular::similarity(mgangular::signature(cw,N),mgangular::signature(ccw,N))>60.0)return false;
 return true;
}
static bool directCardHit(){
 u32 seed=0x7ab41u;
 for(int trial=0;trial<256;++trial){
  mgcards::Grid g;g.columns=1+random(seed)%20;g.width=1+random(seed)%100;g.height=1+random(seed)%100;g.gap=random(seed)%16;g.pad=random(seed)%20;g.count=1+random(seed)%5000;g.visibleRows=1+random(seed)%30;g.scroll=random(seed)%(g.maxScroll()+1);
  auto reference=[&](int x,int y){for(int i=g.first();i<g.end();++i){auto r=g.card(i);if(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom)return i;}return -1;};
  for(int k=0;k<256;++k){int x=(int)(random(seed)%(g.columns*(g.width+g.gap)+2*g.pad+10))-5,y=(int)(random(seed)%((g.visibleRows+1)*(g.height+g.gap)+2*g.pad+10))-5;if(g.hit(x,y)!=reference(x,y))return false;}
  for(int i=g.first();i<g.end();++i){auto r=g.card(i);const int xs[]={r.left-1,r.left,r.right-1,r.right},ys[]={r.top-1,r.top,r.bottom-1,r.bottom};for(int x:xs)for(int y:ys)if(g.hit(x,y)!=reference(x,y))return false;}
 }
 return true;
}
static bool repeatedAngularCache(){
 Config c;c.enabled=1;c.button=2;c.sensitivity=75;c.ng=1;
 if(!c.g.reserve(1))return false;auto& g=c.g[0];initgesture(g,1,0);g.button=2;g.actions[0].type=2;
 g.count=257;if(!g.samples.reserve(g.count))return false;
 P down[]={{0,0},{0,100}},upShape[]={{0,100},{0,0}};
 for(int k=0;k<g.count;++k)if(!normalize(k<128?down:upShape,2,g.samples.write(k)))return false;
 auto check=[&](Snapshot* s){if(!s||!s->angular||!s->angularOffsets)return false;
  for(int k=0;k<g.count;++k){auto want=mgangular::signature(g.samples[k],N);const auto& got=s->angular[s->angularOffsets[0]+k];if(want.valid!=got.valid||want.closedness!=got.closedness||memcmp(want.ux,got.ux,sizeof(want.ux))||memcmp(want.uy,got.uy,sizeof(want.uy)))return false;}return true;};
 auto* first=buildSnapshot(c);if(!check(first)){release(first);return false;}
 if(!g.samples.reserve(g.count)||!normalize(upShape,2,g.samples.write(1))){release(first);return false;}
 auto* changed=buildSnapshot(c,first);bool ok=check(changed);release(changed);release(first);return ok;
}
static int run(){
 if(!angularPruning())return 42;
 if(!directCardHit())return 43;
 if(!repeatedAngularCache())return 44;
 if(!manyShapes())return 20+manyShapesStage;
 if(!animatedListSlots())return 31;
 if(!incompleteGestureInput())return 32;
 if(!centeredShapePreview())return 33;
 if(!normalization())return 34;
 if(!regex())return 35;
 if(!runtime())return 36;
 if(!raster())return 37;
 if(!trailGrowth())return 38;
 if(!json())return 39;
 if(!nativeExplorerActions())return 40;
 if(!localGesturePriority())return 41;
 return 0;
}
}
