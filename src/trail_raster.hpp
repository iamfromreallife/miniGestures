#pragma once
static inline int trailArgbToColorRef(u32 v){return ((v>>16)&255)|(v&0xff00)|((v&255)<<16);}
static inline void trailHex(int c,W* out){const W* digits=L"0123456789ABCDEF";out[0]=L'#';for(int i=0;i<3;i++){int v=(c>>(8*i))&255;out[1+i*2]=digits[v>>4];out[2+i*2]=digits[v&15];}out[7]=0;}
static inline bool parseTrailHex(const W* s,int& color){if(*s==L'#')s++;if(len(s)!=6)return false;int value=0;for(int i=0;i<6;i++){W c=fold(s[i]);int n=c>=L'0'&&c<=L'9'?c-L'0':c>=L'a'&&c<=L'f'?c-L'a'+10:-1;if(n<0)return false;value|=n<<((i/2)*8+(i%2?0:4));}color=value;return true;}
static inline u32 trailPixel(int c,int a){return ((u32)a<<24)|(((c&255)*a/255)<<16)|((((c>>8)&255)*a/255)<<8)|(((c>>16)&255)*a/255);}
struct TrailBounds{int x,y,w,h;};
static inline TrailBounds trailBounds(const P* p,int n,int width){int x=p[0].x,y=p[0].y,r=x,b=y;for(int i=1;i<n;i++){x=minn(x,p[i].x);y=minn(y,p[i].y);r=maxn(r,p[i].x);b=maxn(b,p[i].y);}int pad=width/2+3;return {x-pad,y-pad,r-x+2*pad+1,b-y+2*pad+1};}
struct TrailStamp{int width=0,color=0;u32 lut[256];};
// Analytical capsule rasterization: visits each affected pixel once per segment
// instead of stamping a full disc at every Bresenham pixel. Max-alpha compositing
// guarantees bit-exact equivalence between incremental and full rasterization.
static inline void rasterTrail(u32* dst,TrailBounds b,const P* p,int n,int width,int color,TrailStamp* cache=nullptr){
 if(n<2||b.w<=0||b.h<=0)return;
 TrailStamp local;auto& brush=cache?*cache:local;
 if(brush.width!=width||brush.color!=color){
  brush.width=width;brush.color=color;
  for(int a=0;a<256;++a)brush.lut[a]=trailPixel(color,a);
 }
 const float rad=width*0.5f,outer=rad+0.75f,outer2=outer*outer;
 const int pad=(int)outer+2;
 for(int i=1;i<n;i++){
  const float ax=(float)(p[i-1].x-b.x)+0.5f,ay=(float)(p[i-1].y-b.y)+0.5f;
  const float bx=(float)(p[i].x-b.x)+0.5f,by=(float)(p[i].y-b.y)+0.5f;
  const float vx=bx-ax,vy=by-ay,den=vx*vx+vy*vy;
  int minx=maxn(0,(int)(minn(p[i-1].x,p[i].x)-b.x)-pad);
  int maxx=minn(b.w-1,(int)(maxn(p[i-1].x,p[i].x)-b.x)+pad);
  int miny=maxn(0,(int)(minn(p[i-1].y,p[i].y)-b.y)-pad);
  int maxy=minn(b.h-1,(int)(maxn(p[i-1].y,p[i].y)-b.y)+pad);
  for(int y=miny;y<=maxy;y++){
   u32* row=dst+(up)y*b.w;
   const float py=y+0.5f;
   for(int x=minx;x<=maxx;x++){
    if((row[x]>>24)==255)continue;
    const float px=x+0.5f;
    float t=den>1e-6f?((px-ax)*vx+(py-ay)*vy)/den:0.0f;
    if(t<0.0f)t=0.0f;else if(t>1.0f)t=1.0f;
    const float dx=px-(ax+t*vx),dy=py-(ay+t*vy),d2=dx*dx+dy*dy;
    if(d2>=outer2)continue;
    const float d=std::sqrt(d2);
    float cov=(outer-d)/1.25f;
    if(cov<=0.0f)continue;
    if(cov>1.0f)cov=1.0f;
    const u32 a=(u32)(cov*255.0f+0.5f);
    if(a>(row[x]>>24))row[x]=brush.lut[a];
   }
  }
 }
}
static inline bool trailContains(TrailBounds a,TrailBounds b){return b.x>=a.x&&b.y>=a.y&&b.x+b.w<=a.x+a.w&&b.y+b.h<=a.y+a.h;}
static inline TrailBounds trailGrow(TrailBounds b,TrailBounds old){if(old.w&&old.h){int r=maxn(b.x+b.w,old.x+old.w),d=maxn(b.y+b.h,old.y+old.h);b.x=minn(b.x,old.x);b.y=minn(b.y,old.y);b.w=r-b.x;b.h=d-b.y;}int x=b.x>=0?b.x/128*128:(b.x-127)/128*128,y=b.y>=0?b.y/128*128:(b.y-127)/128*128;return {x,y,((b.x+b.w-x+127)/128)*128,((b.y+b.h-y+127)/128)*128};}

static inline bool copyTrailPixels(u32* dst,TrailBounds to,const u32* src,TrailBounds from){
 if(!dst||!src||from.w<=0||from.h<=0||!trailContains(to,from))return false;
 int dx=from.x-to.x,dy=from.y-to.y;
 for(int y=0;y<from.h;y++)memcpy(dst+(up)(dy+y)*to.w+dx,src+(up)y*from.w,(up)from.w*sizeof(u32));return true;
}
