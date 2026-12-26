#pragma once
#include <array>
#include <algorithm>
#include <cstdlib>
#include <limits>
// Four-part concert-pitch arranger. No invented pitch classes.
inline std::array<int,4> arrangeSax(std::array<int,4> seed, std::array<int,4> old, int style, bool range, bool smart){
 constexpr int lo[4]={49,44,44,36}, hi[4]={80,75,75,67};
 std::array<int,4> best=seed, cur{}; int bestCost=std::numeric_limits<int>::max();
 auto search=[&](auto&& self,int i,int cost)->void{
  if(i==4){if(cost<bestCost){bestCost=cost;best=cur;}return;}
  for(int p=seed[i]%12;p<=127;p+=12){
   if(range && (p<lo[i]||p>hi[i]))continue;
   if(i==0 && (!range || (seed[0]>=lo[0]&&seed[0]<=hi[0])) && p!=seed[0])continue;
   int c=cost+3*std::abs(p-seed[i]);
   if(i==0)c+=20*std::abs(p-seed[i]);
   if(smart && old[i]>=0)c+= (p==old[i]?0:12+2*std::abs(p-old[i]));
   if(i){int gap=cur[i-1]-p; if(gap<0)c+=500-20*gap; if(gap==0)c+=18;
    int maxGap=style==2?7:style==3?16:12;
    c+=4*std::max(0,gap-maxGap);
    if(p<53 && gap>0 && gap<3)c+=18;
    if(style==3 && i==3 && gap<5)c+=12;
   }
   if(c>=bestCost)continue;cur[i]=p;self(self,i+1,c);
  }
 };search(search,0,0);return best;
}
