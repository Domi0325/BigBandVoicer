#pragma once
// v0.3.6 lead / ensemble note dynamics. Pure, note-on only, no state.
//
// With SWAM's "Vel. Hard" attack mode MIDI velocity sets how hard a note starts,
// not how loud it is: in the Alto 1 measurements velocity 20 -> 127 shortens the
// 20-80 % rise from about 106 ms to 2.5 ms while the sustained level moves by
// only about 0.4 dB. Attack is therefore handled as a rise TIME and converted to
// velocity through the measured curve; loudness stays with Expression.
#include <algorithm>
#include <cmath>
#include "JazzAttack.h"
namespace bbv {
struct RoleDynamics {
    float intensity=1.f;    // 0 = incoming velocity unchanged, 1 = full effect
    float scale=1.f;        // relative velocity scaling
    int min=1, max=127;     // the playing range 1..127 is mapped into this range
    float attack=1.f;       // rise-time multiplier, above 1 = softer
};
// Inverse of velocityForRise on the measured part of the curve.
inline float riseForVelocity(float v,const InstrumentProfile& p) noexcept {
    if(v<=float(measuredVelocity.front())) return p.riseMs.front();
    for(size_t i=1;i<p.riseMs.size();++i) if(v<=float(measuredVelocity[i])){
        const float t=(v-float(measuredVelocity[i-1]))/float(measuredVelocity[i]-measuredVelocity[i-1]);
        return p.riseMs[i-1]+t*(p.riseMs[i]-p.riseMs[i-1]);
    }
    return p.riseMs.back();
}
inline int roleVelocity(int input,const RoleDynamics& d,const InstrumentProfile& instrument,float trim) noexcept {
    input=std::clamp(input,1,127);
    const float amount=std::clamp(d.intensity,0.f,1.f);
    if(amount<=0.f) return input;
    float v=std::clamp(float(input)*std::max(0.f,d.scale),1.f,127.f);
    const float lo=float(std::clamp(std::min(d.min,d.max),1,127)), hi=float(std::clamp(std::max(d.min,d.max),1,127));
    v=lo+(v-1.f)/126.f*(hi-lo);
    const float stretch=std::clamp(d.attack*trim,.1f,8.f);
    if(std::abs(stretch-1.f)>1e-4f){
        // Below velocity 20 nothing was measured: never push softer notes up,
        // and never go below 20 on the strength of the curve alone.
        const float w=velocityForRise(riseForVelocity(v,instrument)*stretch,instrument);
        if(!(stretch>1.f && v<=float(measuredVelocity.front()))) v=stretch>1.f?std::min(v,w):std::max(v,w);
        v=std::clamp(v,lo,hi); // the range is a hard limit at full intensity
    }
    return std::clamp(int(std::lround(float(input)+amount*(v-float(input)))),1,127);
}
// Starting points, NOT validated styles: provisional until the owner's listening
// test. Loading one only writes the visible parameters.
struct DynamicsProfile { const char* name; bool ensemble; RoleDynamics d; };
inline constexpr std::array<DynamicsProfile,8> dynamicsProfiles{{
    {"Lead: Neutral (unchanged)",false,{1.f,1.f,1,127,1.f}},
    {"Lead: Gentle ballad",false,{1.f,1.f,20,104,1.f}},
    {"Lead: Big band bite",false,{1.f,1.f,40,127,.85f}},
    {"Ensemble: Neutral (unchanged)",true,{1.f,1.f,1,127,1.f}},
    {"Ensemble: Jazz Ballad",true,{1.f,1.f,20,52,1.f}},
    {"Ensemble: Cool / soft swing",true,{1.f,1.f,24,72,1.f}},
    {"Ensemble: Classic swing",true,{1.f,1.f,30,90,1.f}},
    {"Ensemble: Shout chorus",true,{1.f,1.f,45,120,.9f}}
}};
}
