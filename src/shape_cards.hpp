#pragma once
#include <vector>
#include <algorithm>
// A compact, DPI-independent card grid. The same geometry drives paint and hit testing.
namespace mgcards {
struct Rect { int left,top,right,bottom; };
inline int smaller(int a,int b){return a<b?a:b;}
struct Grid {
 int columns=0,width=0,height=0,gap=0,pad=0,count=0,scroll=0,visibleRows=0;
 int rows()const{return columns&&count?1+(count-1)/columns:0;}
 int maxScroll()const{return rows()>visibleRows?rows()-visibleRows:0;}
 int first()const{return columns?scroll*columns:0;}
 int end()const{long long n=(static_cast<long long>(scroll)+visibleRows+1)*columns;return n<count?(int)n:count;}
 Rect card(int i) const {
  int x=pad+(i%columns)*(width+gap),y=pad+(i/columns-scroll)*(height+gap);
  return {x,y,x+width,y+height};
 }
 int hit(int x,int y) const {
  // Retain the old scan for unusual geometry (including overlapping cards).
  if(columns<=0||width<=0||height<=0||count<=0||gap<0||scroll<0){
   for(int i=first();i<end();i++){auto r=card(i);if(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom)return i;}
   return -1;
  }
  const long long dx=(long long)x-pad,dy=(long long)y-pad;
  if(dx<0||dy<0)return -1;
  const long long sx=(long long)width+gap,sy=(long long)height+gap;
  const long long col=dx/sx,row=dy/sy;
  if(col>=columns||dx%sx>=width||dy%sy>=height||row>visibleRows)return -1;
  const long long index=(row+scroll)*columns+col;
  return index<count?(int)index:-1;
 }
};
inline Grid fit(int width,int height,int count,int pad,int gap,int maxW,int maxH){
 Grid result{};result.gap=gap;result.pad=pad;
 if(count<=0||width<=2*pad||height<=2*pad)return result;
 int best=-1;
 for(int columns=1;columns<=count;columns++){
  int rows=(count+columns-1)/columns;
  int w=smaller(maxW,(width-2*pad-(columns-1)*gap)/columns);
  int h=smaller(maxH,(height-2*pad-(rows-1)*gap)/rows);
  if(w<=0||h<=0)continue;
  int score=smaller(w,h);
  if(score>best||(score==best&&w*h>result.width*result.height)){
   result.columns=columns;result.width=w;result.height=h;result.count=count;best=score;
  }
 }
 result.visibleRows=result.rows();return result;
}
// Large collections keep readable cards and scroll in whole rows.
inline Grid scrollable(int width,int height,int count,int pad,int gap,int maxW,int maxH,int scroll){
 Grid g{};g.pad=pad;g.gap=gap;
 if(count<=0||width<=2*pad||height<=2*pad)return g;
 if(count<=16)return fit(width,height,count,pad,gap,maxW,maxH);
 g.count=count;g.width=smaller(maxW,width-2*pad);g.height=smaller(maxH,height-2*pad);
 g.columns=smaller(count,(width-2*pad+gap)/(g.width+gap));if(g.columns<1)g.columns=1;
 g.visibleRows=(height-2*pad+gap)/(g.height+gap);if(g.visibleRows<1)g.visibleRows=1;
 g.scroll=scroll<0?0:smaller(scroll,g.maxScroll());return g;
}
inline Rect box(int x1,int y1,int x2,int y2){return {smaller(x1,x2),smaller(y1,y2),x1>x2?x1:x2,y1>y2?y1:y2};}
using Selection=std::vector<unsigned char>;
inline bool selected(const Selection& s,int i){return i>=0&&(size_t)i<s.size()&&s[i]!=0;}
inline bool any(const Selection& s){for(auto b:s)if(b)return true;return false;}
inline Selection single(int count,int i){Selection s(count,0);if(i>=0&&i<count)s[i]=1;return s;}
inline Selection all(int count){return Selection(count,1);}
inline Selection range(int count,int first,int last){
 Selection s(count,0);if(first>last)std::swap(first,last);
 for(int i=first<0?0:first;i<count&&i<=last;++i)s[i]=1;return s;
}
inline Selection click(const Selection& base,int count,int anchor,int hit,bool ctrl,bool shift){
 if(hit<0)return ctrl||shift?base:Selection(count,0);
 if(shift){auto s=range(count,anchor<0?hit:anchor,hit);if(ctrl)for(int i=0;i<count;++i)s[i]=static_cast<unsigned char>(s[i]!=0||selected(base,i));return s;}
 if(ctrl){auto s=base;s.resize(count);s[hit]^=1;return s;}
 return single(count,hit);
}
inline Selection marquee(const Selection& base,const Grid& grid,Rect r,bool ctrl,bool shift){
 Selection s=(ctrl||shift)?base:Selection{};s.resize(grid.count);
 for(int i=grid.first();i<grid.end();++i){auto q=grid.card(i);
  if(q.left<r.right&&q.right>r.left&&q.top<r.bottom&&q.bottom>r.top)s[i]=ctrl&&!shift?!selected(base,i):1;
 }return s;
}
inline unsigned testMask(const Selection& s){unsigned n=0;for(int i=0;i<32&&(size_t)i<s.size();++i)if(s[i])n|=1u<<i;return n;}
}
