#pragma once
#include <cmath>
// Continuous-direction recognizer with:
// - Start/end micro-hook trimming for raw mouse strokes
// - 48 smoothed unit tangents (no atan2 in matching)
// - Bounded global rotation alignment (+/-12 deg) with proportional cost
// - Exact LB_Keogh lower-bound pre-filter + Sakoe-Chiba banded DTW (+/-7)
// - Local sliding-window worst-error guard + closedness disambiguation
namespace mgangular {
constexpr int points=49, segments=points-1, dtwBand=7;
constexpr double pi=3.1415926535897932384626433832795;
constexpr float maxRotRad=0.20943951f; // 12 degrees
constexpr double maxRotPenalty=2.5;    // max score deduction at 12 degrees
struct Signature {
 float ux[segments], uy[segments];
 float minX[segments], maxX[segments], minY[segments], maxY[segments]; // LB_Keogh envelope
 float closedness; // chord(start,end) / arcLength in [0, 1]
 bool valid;
};
inline void buildEnvelope(Signature& s){
 for(int i=0;i<segments;i++){
  int lo=i>dtwBand?i-dtwBand:0,hi=i+dtwBand<segments?i+dtwBand:segments-1;
  float lx=s.ux[lo],hx=lx,ly=s.uy[lo],hy=ly;
  for(int j=lo+1;j<=hi;j++){
   if(s.ux[j]<lx)lx=s.ux[j];if(s.ux[j]>hx)hx=s.ux[j];
   if(s.uy[j]<ly)ly=s.uy[j];if(s.uy[j]>hy)hy=s.uy[j];
  }
  s.minX[i]=lx;s.maxX[i]=hx;s.minY[i]=ly;s.maxY[i]=hy;
 }
}
template<class P> inline double distance(P a,P b){
 const double x=(double)b.x-a.x,y=(double)b.y-a.y;
 return std::sqrt(x*x+y*y);
}
template<class P> inline bool reached(P a,P b,int limit){
 const double x=(double)b.x-a.x,y=(double)b.y-a.y;
 return x*x+y*y>=(double)limit*limit;
}
template<class P> inline Signature signature(const P* p,int n){
 Signature result{};if(!p||n<2)return result;
 constexpr int cachedSegments=999;
 double lengths[cachedSegments];
 const bool cached=n<=cachedSegments+1;
 double total=0;for(int i=1;i<n;i++){double d=distance(p[i-1],p[i]);if(cached)lengths[i-1]=d;total+=d;}
 auto rawLen=[&](int j){return cached?lengths[j-1]:distance(p[j-1],p[j]);};
 if(!(total>0))return result;
 // Trim tiny high-angle start/end hooks caused by physical button press/release
 // on raw multi-segment strokes (never trims short or 2-5 point synthetic strokes).
 int first=0,last=n-1;
 if(n>=6&&total>=40.0){
  auto sharpTurn=[&](int a,int b,int c){
   double dx1=(double)p[b].x-p[a].x,dy1=(double)p[b].y-p[a].y;
   double dx2=(double)p[c].x-p[b].x,dy2=(double)p[c].y-p[b].y;
   double m1=std::sqrt(dx1*dx1+dy1*dy1),m2=std::sqrt(dx2*dx2+dy2*dy2);
   if(m1<=1e-9||m2<=1e-9)return false;
   return (dx1*dx2+dy1*dy2)/(m1*m2)<0.42; // > ~65 deg abrupt hook
  };
  double startTrim=0,endTrim=0,maxTrim=total*0.045;
  while(first+3<last&&startTrim+rawLen(first+1)<=maxTrim&&sharpTurn(first,first+1,first+2)){
   startTrim+=rawLen(first+1);++first;
  }
  while(last-3>first&&endTrim+rawLen(last)<=maxTrim&&sharpTurn(last-2,last-1,last)){
   endTrim+=rawLen(last);--last;
  }
  if(first>0||last<n-1){
   total-=startTrim+endTrim;
   if(!(total>0)){first=0;last=n-1;total=0;for(int i=1;i<n;i++)total+=rawLen(i);}
  }
 }
 double rx[points],ry[points];
 rx[0]=p[first].x;ry[0]=p[first].y;
 int j=first+1;double run=0,d=rawLen(j);
 for(int k=1;k<points-1;k++){
  const double target=total*k/(points-1);
  while(j<last&&(d==0||run+d<target)){run+=d;++j;d=rawLen(j);}
  double t=d?(target-run)/d:1;if(t<0)t=0;if(t>1)t=1;
  rx[k]=p[j-1].x+((double)p[j].x-p[j-1].x)*t;
  ry[k]=p[j-1].y+((double)p[j].y-p[j-1].y)*t;
 }
 rx[points-1]=p[last].x;ry[points-1]=p[last].y;
 // Light 1-pass [0.25, 0.5, 0.25] smoothing preserves endpoints and corners
 // while suppressing high-DPI mouse jitter and integer-grid stair-stepping.
 double sx[points],sy[points];
 sx[0]=rx[0];sy[0]=ry[0];
 for(int k=1;k<points-1;k++){
  sx[k]=0.25*rx[k-1]+0.5*rx[k]+0.25*rx[k+1];
  sy[k]=0.25*ry[k-1]+0.5*ry[k]+0.25*ry[k+1];
 }
 sx[points-1]=rx[points-1];sy[points-1]=ry[points-1];
 float lastUx=1.0f,lastUy=0.0f;
 for(int k=0;k<segments;k++){
  double dx=sx[k+1]-sx[k],dy=sy[k+1]-sy[k];
  double mag=std::sqrt(dx*dx+dy*dy);
  if(mag>1e-9){lastUx=(float)(dx/mag);lastUy=(float)(dy/mag);}
  result.ux[k]=lastUx;result.uy[k]=lastUy;
 }
 double chord=distance(p[first],p[last]);
 double ratio=chord/total;
 result.closedness=(float)(ratio<0?0:ratio>1?1:ratio);
 buildEnvelope(result);
 result.valid=true;return result;
}
inline float stepCost(float dot){
 float s2=0.5f*(1.0f-dot);
 if(s2<=0.0f)return 0.0f;
 if(s2>=1.0f)return 1.0f;
 return 0.35f*std::sqrt(s2)+0.65f*s2;
}
inline double similarityAbove(const Signature& a,const Signature& b,double floor){
 if(!a.valid||!b.valid)return -1;
 // Mild closedness penalty distinguishes closed vs open shapes (e.g. O vs C).
 const double closeDiff=std::fabs((double)a.closedness-(double)b.closedness);
 const double closePenalty=closeDiff>0.35?(closeDiff-0.35)*18.0:0.0;
 // Estimate small global wrist-tilt rotation only from already-similar segments
 // (dot > 0.7, within ~45 deg), so unaligned corner shifts or wrong suffixes do
 // not induce a spurious rotation. Rotating a by -theta preserves b's envelope.
 float sumDot=0.0f,sumCross=0.0f;int alignedCount=0;
 for(int i=0;i<segments;i++){
  float d=a.ux[i]*b.ux[i]+a.uy[i]*b.uy[i];
  if(d>0.7f){sumDot+=d;sumCross+=a.ux[i]*b.uy[i]-a.uy[i]*b.ux[i];++alignedCount;}
 }
 float rux[segments],ruy[segments];
 const float* axPtr=a.ux;const float* ayPtr=a.uy;
 double rotPenalty=0.0;
 if(alignedCount>=segments/2&&sumDot>0.0f){
  float theta=std::atan2(sumCross,sumDot);
  if(theta>maxRotRad)theta=maxRotRad;
  else if(theta<-maxRotRad)theta=-maxRotRad;
  if(std::fabs(theta)>0.01745f){ // > 1 deg
   const float cs=std::cos(theta),sn=std::sin(theta);
   for(int i=0;i<segments;i++){
    rux[i]=a.ux[i]*cs-a.uy[i]*sn;
    ruy[i]=a.ux[i]*sn+a.uy[i]*cs;
   }
   axPtr=rux;ayPtr=ruy;
   rotPenalty=(std::fabs((double)theta)/(double)maxRotRad)*maxRotPenalty;
  }
 }
 const double fixedPenalty=closePenalty+rotPenalty;
 const double maxCost=floor>=0?(100.0-fixedPenalty-floor)*(segments/100.0)+1e-5:1e9;
 if(floor>=0&&maxCost<0.0)return -1;

 // Exact LB_Keogh lower bound: rejects incompatible candidates before DTW.
 if(floor>=0){
  float lb=0.0f;
  for(int i=0;i<segments;i++){
   const float ax=axPtr[i],ay=ayPtr[i];
   const float dx=ax>=0.0f?ax*b.maxX[i]:ax*b.minX[i];
   const float dy=ay>=0.0f?ay*b.maxY[i]:ay*b.minY[i];
   lb+=stepCost(dx+dy);
   if((double)lb>maxCost)return -1;
  }
 }

 constexpr float inf=1e30f;
 constexpr int bandWidth=2*dtwBand+1;
 float prev[segments],curr[segments];
 unsigned char parent[segments][bandWidth];
 float cellCost[segments][bandWidth];
 for(int j=0;j<segments;j++)prev[j]=inf;
 const float c0=stepCost(axPtr[0]*b.ux[0]+ayPtr[0]*b.uy[0]);
 prev[0]=c0;parent[0][dtwBand]=0;cellCost[0][dtwBand]=c0;
 for(int j=1;j<=dtwBand&&j<segments;j++){
  const float c=stepCost(axPtr[0]*b.ux[j]+ayPtr[0]*b.uy[j]);
  prev[j]=prev[j-1]+c;parent[0][j+dtwBand]=2;cellCost[0][j+dtwBand]=c;
 }
 if(floor>=0&&(double)c0>maxCost)return -1;

 for(int i=1;i<segments;i++){
  const int lo=i>dtwBand?i-dtwBand:0;
  const int hi=i+dtwBand<segments?i+dtwBand:segments-1;
  const float ax=axPtr[i],ay=ayPtr[i];
  float rowMin=inf;
  if(lo>0)curr[lo-1]=inf;
  for(int j=lo;j<=hi;j++){
   float best=prev[j];unsigned char dir=1; // up (i-1, j)
   if(j>lo&&curr[j-1]<best){best=curr[j-1];dir=2;} // left (i, j-1)
   if(j>0&&prev[j-1]<=best){best=prev[j-1];dir=0;} // diag (i-1, j-1)
   const float c=stepCost(ax*b.ux[j]+ay*b.uy[j]);
   const float v=best+c;
   curr[j]=v;
   const int slot=j-i+dtwBand;
   parent[i][slot]=dir;cellCost[i][slot]=c;
   if(v<rowMin)rowMin=v;
  }
  if(hi+1<segments)curr[hi+1]=inf;
  if(floor>=0&&(double)rowMin>maxCost)return -1;
  for(int j=lo;j<=hi;j++)prev[j]=curr[j];
  if(lo>0)prev[lo-1]=inf;
  if(hi+1<segments)prev[hi+1]=inf;
 }

 // Local sliding-window guard along the optimal DTW path: penalizes a localized
 // severe mismatch (e.g. wrong suffix on a shared prefix) without affecting
 // monotonic lower-bound pruning (since this penalty is always >= 0).
 float pathCosts[2*segments];
 int pathLen=0,ci=segments-1,cj=segments-1;
 while(pathLen<2*segments){
  const int slot=cj-ci+dtwBand;
  pathCosts[pathLen++]=cellCost[ci][slot];
  if(ci==0&&cj==0)break;
  const unsigned char dir=parent[ci][slot];
  if(dir==0){--ci;--cj;}else if(dir==1){--ci;}else{--cj;}
 }
 double localPenalty=0.0;
 constexpr int win=8;
 if(pathLen>=win){
  float wsum=0.0f,worst=0.0f;
  for(int k=0;k<pathLen;k++){
   wsum+=pathCosts[k];
   if(k>=win)wsum-=pathCosts[k-win];
   if(k>=win-1){float avg=wsum/win;if(avg>worst)worst=avg;}
  }
  if(worst>0.35f)localPenalty=((double)worst-0.35)*45.0;
 }

 double score=100.0*(1.0-(double)prev[segments-1]/segments)-fixedPenalty-localPenalty;
 if(score<0)score=0;
 if(score>100)score=100;
 return score;
}
inline double similarity(const Signature& a,const Signature& b){
 return similarityAbove(a,b,-1.0);
}
inline long long rank(double score){return score<0?-1:(long long)(score*10000000+0.5);}
inline int percent(double score){return score<0?-1:(int)(score+0.5);}
}
