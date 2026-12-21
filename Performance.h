#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
struct Performance {
 struct Preset { const char* name; float cents, rate, depth; };
 static constexpr Preset presets[]={{"Tight Funk",2,4.8f,5},{"Classic Swing",3,5.25f,18},{"Soul / Motown",4,5.25f,20},{"Jazz Ballad",5,5.3f,30},{"Modern Gospel",4,5.5f,22},{"Smooth Jazz",3,5.2f,20},{"Latin / Samba",3,5.4f,12},{"Loose Jazz",6,5.3f,25},{"Studio Precision",1,5.25f,5},{"Count Basie Orchestra",3,5.5f,15},{"Glenn Miller Orchestra",3,5.7f,22},{"Duke Ellington Orchestra",6,5.75f,30},{"Buddy Rich Big Band",3,5.7f,15},{"Thad Jones / Mel Lewis",4,5.5f,20},{"Maynard Ferguson",4,6,25},{"Gordon Goodwin",2,5.5f,12},{"Tower of Power",2,5.25f,5},{"Earth, Wind & Fire",3,5.75f,12},{"The Memphis Horns",4,5.25f,18},{"The Brecker Brothers",3,6,18},{"Cool Jazz",3,5.1f,12},{"Fast Swing",3,5.6f,10},{"Modern Big Band",3,5.4f,15}};
 uint32_t rng=12345; float random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(rng>>8)/8388608.f-1.f;}
 struct Player {float offset=0, phase=0, rate=5.25f, age=0, drift=0;}; std::array<Player,16> players{};
 void start(int c,float rate){auto& p=players[c];p.offset=random();p.phase=random()*3.14159f;p.rate=rate+random()*.35f;p.age=0;p.drift=0;}
 float tick(int c,float dt,float cents,float depth,float onset,float amount){auto& p=players[c];p.age+=dt;p.phase=std::fmod(p.phase+dt*p.rate*6.2831853f,6.2831853f);p.drift=.98f*p.drift+.02f*random();float env=std::clamp((p.age-onset)/.35f,0.f,1.f);return amount*(cents*(p.offset+p.drift*.5f)+depth*.5f*env*std::sin(p.phase));}
 static int bend(float cents,float range){return std::clamp(int(std::lround(8192+8192*cents/(100*range))),0,16383);}
};
