#pragma once
#include "model.hpp"
// Editor thread only. The key includes every input to the thumbnail rasterizer;
// row position is deliberately absent because the bitmap is drawn at its origin.
struct PreviewKey {
 const P* points;int w,h,arrow,thickness;DWORD color,bg;
};
struct PreviewCache {
 static constexpr int capacity=128,maxPixels=65536;static constexpr up budgetPixels=393216;
 struct Entry {u64 hash;P points[N];int w,h,arrow,thickness;DWORD color,bg;unsigned long long age;u32* pixels;};
 Entry entries[capacity]{};unsigned long long clock=0;up usedPixels=0;
 static u64 hashKey(const PreviewKey& k){
  u64 h=14695981039346656037ULL;
  auto mix=[&](u64 v){h^=v;h*=1099511628211ULL;};
  mix((u64)(u32)k.w|((u64)(u32)k.h<<32));
  mix((u64)(u32)k.arrow|((u64)(u32)k.thickness<<32));
  mix((u64)k.color|((u64)k.bg<<32));
  for(int i=0;i<N;i++)mix((u64)(u32)k.points[i].x|((u64)(u32)k.points[i].y<<32));
  return h;
 }
 void drop(Entry& e){if(e.pixels){usedPixels-=(up)e.w*e.h;freep(e.pixels);e.pixels=nullptr;}e.age=0;e.hash=0;}
 static bool cacheable(const PreviewKey& k){return k.w>0&&k.h>0&&(up)k.w*k.h<=maxPixels;}
 const u32* find(const PreviewKey& k){if(!cacheable(k))return nullptr;u64 h=hashKey(k);for(auto& e:entries)if(e.pixels&&e.hash==h&&e.w==k.w&&e.h==k.h&&e.arrow==k.arrow&&e.thickness==k.thickness&&e.color==k.color&&e.bg==k.bg&&sameShape(e.points,k.points)){e.age=++clock;return e.pixels;}return nullptr;}
 // Ownership transferred only on success. Retain at most 1.5 MiB of pixels.
 bool remember(const PreviewKey& k,u32* pixels){if(!pixels||!cacheable(k))return false;up n=(up)k.w*k.h;while(usedPixels+n>budgetPixels){Entry* oldest=nullptr;for(auto& e:entries)if(e.pixels&&(!oldest||e.age<oldest->age))oldest=&e;if(!oldest)return false;drop(*oldest);}Entry* victim=&entries[0];for(auto& e:entries){if(!e.pixels){victim=&e;break;}if(e.age<victim->age)victim=&e;}drop(*victim);usedPixels+=n;victim->hash=hashKey(k);memcpy(victim->points,k.points,sizeof(victim->points));victim->w=k.w;victim->h=k.h;victim->arrow=k.arrow;victim->thickness=k.thickness;victim->color=k.color;victim->bg=k.bg;victim->age=++clock;victim->pixels=pixels;return true;}
 void clear(){for(auto& e:entries)drop(e);clock=0;usedPixels=0;}
};
