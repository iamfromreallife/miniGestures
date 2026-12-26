#pragma once
#include "recognition.hpp"
// Original single-stroke shapes. Direction numbers correspond to the 8-point compass.
static constexpr P dirs[8]={{0,-100},{100,-100},{100,0},{100,100},{0,100},{-100,100},{-100,0},{-100,-100}};
static inline bool compass(int a,int b,P*out){if(a<0||a>=8||b>7)return false;P p[3]={{0,0},dirs[a],{0,0}};if(b>=0)p[2]={p[1].x+dirs[b].x,p[1].y+dirs[b].y};return normalize(p,b<0?2:3,out);}
struct Shape{const wchar_t*name;const char*points;};
// Coordinates encoded in a 10-by-10 grid, paired digits. These are original templates, not copied training data.
static constexpr Shape shapes[]={
{L"A","0950997525"},{L"B","090060818364046486886909"},{L"C","705031130517285979"},{L"D","09006093896909"},{L"E","90000575050999"},{L"F","9000090555"},{L"G","705031130517285979775755"},{L"H","000905959099"},{L"I","208050592989"},{L"J","20906068491907"},{L"K","000904904499"},{L"L","000999"},{L"M","0900459099"},{L"N","09009990"},{L"O","50200103060819396989989794917050"},{L"P","09006081836404"},{L"Q","815020020729699792816699"},{L"R","090060818364044499"},{L"S","905000034695998909"},{L"T","00904549"},{L"U","00080919989990"},{L"V","004990"},{L"W","000939659990"},{L"X","0099459009"},{L"Y","0045904549"},{L"Z","00900999"},
{L"0","50200103060819396989989794917050"},{L"1","234049"},{L"2","00509093580999"},{L"3","00909345959909"},{L"4","600696666069"},{L"5","90000565959909"},{L"6","900004095989956505"},{L"7","009049"},{L"8","50200224558698793908165584927050"},{L"9","937030020435759399"},
{L"○ ↻","50709297793907022050"},{L"○ ↺","50200207397997927050"},{L"□","0090990900"},{L"△","50990950"},{L"✓","053990"},{L"?","005090934549"},{L"↯","00900999"},{L"↻","5070929779390702205071"},{L"∞","5572939778553203073855"},{L"↕","595059"},{L"↔","059505"}};
constexpr int SHAPES=sizeof(shapes)/sizeof(shapes[0]);
static inline bool shape(int index,bool reverse,P*out){if(index<0||index>=SHAPES)return false;const char*s=shapes[index].points;P p[64];int n=0;while(s[0]&&s[1]&&n<64){p[n++]={(s[0]-'0')*20,(s[1]-'0')*20};s+=2;}if(reverse)for(int i=0;i<n/2;i++){P t=p[i];p[i]=p[n-1-i];p[n-1-i]=t;}return normalize(p,n,out);}

// All manual templates are candidates for optional snapping. Use the same
// angular matcher as live recognition so editor snapping agrees with runtime.
struct TemplateMatch{int id=0,score=0;long long rank=-1;};
static constexpr int templateSnapThreshold=92;
static inline bool templatePoints(int id,P*out){
 if(id>=2000&&id<2008)return compass(id-2000,-1,out);
 if(id>=2100&&id<2164)return compass((id-2100)/8,(id-2100)%8,out);
 if(id>=2200&&id<2200+SHAPES)return shape(id-2200,false,out);
 if(id>=2300&&id<2300+SHAPES)return shape(id-2300,true,out);return false;
}
struct TemplateCache{
 struct Entry{int id;bool valid;P points[N];mgangular::Signature sig;};
 Entry entries[72+2*SHAPES]{};int count=0;
 TemplateCache(){auto add=[&](int id){auto& e=entries[count++];e.id=id;e.valid=templatePoints(id,e.points);if(e.valid)e.sig=mgangular::signature(e.points,N);};
  for(int i=0;i<8;i++)add(2000+i);for(int i=0;i<64;i++)add(2100+i);for(int i=0;i<SHAPES;i++){add(2200+i);add(2300+i);}
 }
};
static inline TemplateMatch closestTemplate(const P*drawn,P*out){
 static const TemplateCache cache;TemplateMatch best;
 auto sig=mgangular::signature(drawn,N);if(!sig.valid)return best;
 double bestSim=templateSnapThreshold-1e-6;
 for(int i=0;i<cache.count;i++){
  const auto& e=cache.entries[i];if(!e.valid)continue;
  double sim=mgangular::similarityAbove(sig,e.sig,bestSim);
  if(sim+1e-9<templateSnapThreshold)continue;
  long long r=mgangular::rank(sim);int sc=mgangular::percent(sim);
  if(r>best.rank||(r==best.rank&&sc>best.score)){
   best={e.id,sc,r};bestSim=sim;
   for(int k=0;k<N;k++)out[k]=e.points[k];
  }
 }return best;
}
