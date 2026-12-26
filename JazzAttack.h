#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

// v0.3.4: opt-in, note-on-only performance stage.
// Measured Alto 0 Flat / Vel. Hard / Attack Start 2 / expression reported 0.50.
// Other saxes deliberately inherit an UNVALIDATED reference profile.
// Timing, release, controllers, expression and keyswitches are not altered.
namespace bbv {
struct JazzProfile {
    float slowMs, fastMs; // target 20-80% RMS rise, not MIDI latency
    float soloSlowMs, soloFastMs;
};
inline bool jazzProfile(int preset, JazzProfile& result) noexcept {
    // Style targets are provisional musical choices, not measured style constants.
    switch(preset) {
        case 1: result={45,8,65,6}; break; // Classic Swing
        case 3: result={85,25,100,15}; break; // Jazz Ballad
        case 5: result={60,15,80,10}; break; // Smooth Jazz
        case 6: result={40,10,60,8}; break; // Latin
        case 7: result={55,10,80,6}; break; // Loose Jazz
        case 9: result={45,8,65,6}; break; // Basie-inspired
        case 10: result={55,12,70,8}; break; // Miller-inspired
        case 11: result={60,8,90,5}; break; // Ellington-inspired
        case 12: result={30,5,45,3}; break; // Rich-inspired
        case 13: result={40,7,65,5}; break; // Thad-inspired
        case 14: result={30,5,45,3}; break; // Ferguson-inspired
        case 15: result={32,6,50,4}; break; // Goodwin-inspired
        case 20: result={65,18,85,12}; break; // Cool Jazz
        case 21: result={30,5,45,3}; break; // Fast Swing
        case 22: result={40,7,60,5}; break; // Modern Big Band
        default: return false;
    }
    return true;
}
struct InstrumentProfile {
    const char* name;
    bool measured;
    std::array<float,6> riseMs;
};
inline constexpr std::array<int,6> measuredVelocity{20,40,60,80,100,127};
inline constexpr std::array<float,6> altoRise{106.25f,40.f,25.f,10.f,5.f,2.5f};
inline constexpr std::array<InstrumentProfile,4> saxProfiles{{
    {"Alto",true,altoRise},
    {"Tenor 1",false,altoRise},
    {"Tenor 2",false,altoRise},
    {"Baritone",false,altoRise}
}};
inline float velocityForRise(float ms, const InstrumentProfile& p) noexcept {
    if(ms >= p.riseMs.front()) return float(measuredVelocity.front());
    if(ms <= p.riseMs.back()) return float(measuredVelocity.back());
    for(size_t i=1;i<p.riseMs.size();++i) {
        if(ms>=p.riseMs[i]) {
            const float t=(p.riseMs[i-1]-ms)/(p.riseMs[i-1]-p.riseMs[i]);
            return measuredVelocity[i-1]+t*(measuredVelocity[i]-measuredVelocity[i-1]);
        }
    }
    return float(measuredVelocity.back());
}
struct VelocityContext {
    std::array<int,12> history{};
    size_t cursor=0, count=0;
    int64_t lastSample=-1;
    void reset() noexcept { cursor=0;count=0;lastSample=-1; }
    float median() const noexcept {
        if(!count) return 80.f;
        auto a=history;
        std::sort(a.begin(),a.begin()+count);
        return (a[(count-1)/2]+a[count/2])*.5f;
    }
    void expire(int64_t now,double sr) noexcept {
        if(lastSample>=0 && (now<lastSample || now-lastSample>sr*2.0)) reset();
    }
    void observe(int v,int64_t now) noexcept {
        history[cursor]=std::clamp(v,1,127);
        cursor=(cursor+1)%history.size();
        count=std::min(count+1,history.size());
        lastSample=now;
    }
    float compress(int input) const noexcept {
        if(count<4) return float(input);
        float m=median();
        // Strong context can keep deliberate accents; only isolated upper outliers
        // in a soft/medium context are reduced. No claim to infer intention.
        if(m<85.f && input>m+28.f)
            return m+28.f+.25f*(input-m-28.f);
        return float(input);
    }
};
// v0.3.5a: instrument-explicit core so every physical player can use it.
inline int adaptiveVelocityFor(int input,int preset,const InstrumentProfile& instrument,bool solo,
                               float strength,float trim,bool protectOutliers,
                               const VelocityContext& context,float variation) noexcept {
    input=std::clamp(input,1,127);
    JazzProfile style{};
    if(strength<=0.f || !jazzProfile(preset,style)) return input;
    float v=protectOutliers?context.compress(input):float(input);
    float t=std::clamp((v-20.f)/107.f,0.f,1.f);
    float slow=solo?style.soloSlowMs:style.slowMs;
    float fast=solo?style.soloFastMs:style.fastMs;
    // Gentle response, with context still influencing attack.
    float ms=(slow+(fast-slow)*t)*std::clamp(trim,.5f,1.5f);
    float mapped=velocityForRise(ms,instrument);
    // Bound variation; never apply to an unchanged sounding note.
    mapped+=std::clamp(variation,-1.f,1.f)*(solo?3.f:1.5f);
    float mix=std::clamp(strength,0.f,1.f);
    return std::clamp(int(std::lround(input+mix*(mapped-input))),1,127);
}
// v0.3.4 entry point: four-player section by rank. Behaviour unchanged.
inline int adaptiveVelocity(int input,int preset,int voice,bool solo,
                            float strength,float trim,bool protectOutliers,
                            const VelocityContext& context,float variation) noexcept {
    if(voice<0 || voice>=4) return std::clamp(input,1,127);
    return adaptiveVelocityFor(input,preset,saxProfiles[size_t(voice)],solo,strength,trim,protectOutliers,context,variation);
}
}
