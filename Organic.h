#pragma once
#include "Performance.h"
struct Organic {
 struct Player {float age=0, drift=0, target=0, wait=0, personality=0; int note=-1; uint32_t attack=0;};
 std::array<Player,7> players{}; Performance rng;
 std::array<float,6> tick(int i,int note,float dt,int preset,float amount,float onset,uint32_t attack=0){
  auto& p=players[i]; auto s=Performance::presets[preset];
  // attack!=0 only comes from the section engine: same pitch, really played again.
  const bool again=attack && p.attack && attack!=p.attack; p.attack=attack;
  if(note!=p.note || again){p.note=note;p.age=0;p.personality=rng.random();p.target=rng.random();p.wait=.1f;}
  p.age+=dt;p.wait-=dt;if(p.wait<=0){p.target=rng.random();p.wait=.15f+.4f*(rng.random()+1.f);}
  p.drift+=(p.target-p.drift)*std::min(1.f,dt*3.f);
  float env=note<0?0.f:std::clamp((p.age-onset*(1.f+.25f*p.personality))/.35f,0.f,1.f);
  float variation=amount*(.6f*p.personality+.4f*p.drift);
  return {std::clamp(env*s.depth/40.f*amount*(1.f+.25f*variation),0.f,1.f),std::clamp((s.rate-4.f)/3.f+.12f*variation,0.f,1.f),std::clamp(.5f+.2f*variation*s.cents/6.f,0.f,1.f),std::clamp(.25f+.15f*variation,0.f,1.f),std::clamp(env*s.depth/150.f*amount*(1.f+variation),0.f,1.f),std::clamp(.2f+.1f*variation,0.f,1.f)};
 }
};
