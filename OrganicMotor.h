#pragma once
// v0.3.8 Organic Performance Engine 2.0. JUCE-free, no allocation, seeded.
//
// Each value is a continuous curve: random knots joined by an S-curve, plus the
// musical context, then a time-based low-pass, then the user's minimum/maximum as
// a hard limit in controller steps. Nothing depends on the audio buffer size.
// All shapes and constants are provisional musical choices, not measurements.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "SectionRouting.h"
namespace bbv {
enum MotorParam : int { VibDepth=0, VibRate=1, DynPitch=2, Breath=3, Growl=4, KeyNoise=5 };
struct MotorParamSettings {
    bool on=true;
    float lo=0.f, hi=1.f;       // hard limits, 0..1 of the controller range
    float speed=.2f;            // 0 = one swing in about 12 s, 1 = about 0.4 s
    float smoothMs=500.f;
    float intensity=.4f;        // how far the engine moves away from its resting point
    float expression=0.f;       // -1..1, how strongly (and which way) expression counts
};
struct MotorSettings {
    std::array<MotorParamSettings,kCcGroups> p{};
    float coupling=.3f;                          // 0 = independent players, 1 = moving together
    float onset=.25f;                            // seconds until vibrato starts
    float vibLow=.15f, vibHigh=.8f, vibCurve=1.f;// vibrato depth at lowest / highest expression, inside lo..hi
    float styleRate=5.3f, styleDepth=30.f;       // from the performance preset
};
struct MotorNote { int note=-1; uint32_t attack=0; int velocity=80; bool lead=false; };

class OrganicMotor {
public:
    using Output=std::array<std::array<int,kCcGroups>,kPlayers>; // 0..127, -1 = leave alone
    explicit OrganicMotor(uint32_t seed=1){ reset(seed); }
    void reset(uint32_t seed){
        for(int i=0;i<kPlayers;++i){ players[size_t(i)]=Player{}; players[size_t(i)].rng.seed(seed,uint32_t(1000+i)); players[size_t(i)].personality=players[size_t(i)].rng.bipolar();
            for(int k=0;k<kCcGroups;++k) players[size_t(i)].noise[size_t(k)].start(seed,uint32_t(i*8+k)); }
        for(int k=0;k<kCcGroups;++k) common[size_t(k)].start(seed,uint32_t(500+k));
        expression=-1.f; silence=10.f; phrase=0.f;
    }
    // expr 0..1; active: bit per player in the current section.
    Output tick(float dt,float expr,unsigned active,const std::array<MotorNote,kPlayers>& in,const MotorSettings& s){
        dt=std::clamp(dt,0.f,.25f); expr=std::clamp(expr,0.f,1.f);
        expression=expression<0.f?expr:expression+(expr-expression)*blend(dt,.04f);
        bool any=false; for(int i=0;i<kPlayers;++i) any|=(active>>i&1u) && in[size_t(i)].note>=0;
        if(any){ if(silence>.4f) phrase=0.f; phrase+=dt; silence=0.f; } else silence+=dt;
        std::array<float,kCcGroups> shared{}; for(int k=0;k<kCcGroups;++k) shared[size_t(k)]=common[size_t(k)].advance(dt,swing(s.p[size_t(k)].speed));
        Output out; for(int i=0;i<kPlayers;++i) out[size_t(i)]=player(i,dt,(active>>i&1u)!=0,in[size_t(i)],s,shared);
        return out;
    }
    // Largest whole controller steps inside lo..hi; the limits are never crossed.
    static void steps(float lo,float hi,int& a,int& b){
        if(lo>hi) std::swap(lo,hi);
        lo=std::clamp(lo,0.f,1.f); hi=std::clamp(hi,0.f,1.f);
        a=int(std::ceil(lo*127.f-1e-3f)); b=int(std::floor(hi*127.f+1e-3f));
        if(a>b) a=b=std::clamp(int(std::lround((lo+hi)*63.5f)),0,127); // no whole step in between
    }
private:
    struct Rng { uint32_t x=1;
        void seed(uint32_t s,uint32_t id){ uint32_t z=s*0x9E3779B9u+id*0x85EBCA6Bu+0x6D2B79F5u; z=(z^(z>>16))*0x7FEB352Du; z=(z^(z>>15))*0xC2B2AE35u; x=(z^(z>>16))|1u; for(int i=0;i<8;++i) next(); }
        uint32_t next(){ x^=x<<13; x^=x>>17; x^=x<<5; return x; }
        float unit(){ return float(next()>>8)/16777216.f; }
        float bipolar(){ return 2.f*unit()-1.f; } };
    // Smooth, non-periodic: every knot and every distance between knots is new.
    struct Curve { Rng rng; float from=0,to=0,pos=0,length=1;
        void start(uint32_t s,uint32_t id){ rng.seed(s,id); from=knot(0.f); to=knot(from); length=span(); pos=rng.unit()*length; }
        float knot(float last){ const float v=(rng.bipolar()+rng.bipolar()+rng.bipolar())*.55f; return std::clamp(.25f*last+.85f*v,-1.f,1.f); }
        float span(){ return .6f+.8f*rng.unit(); }
        float advance(float dt,float period){ pos+=dt/std::max(.05f,period); while(pos>=length){ pos-=length; from=to; to=knot(from); length=span(); }
            const float t=pos/length; return from+(to-from)*t*t*(3.f-2.f*t); } };
    struct Player { Rng rng; std::array<Curve,kCcGroups> noise{};
        std::array<float,kCcGroups> a{-1,-1,-1,-1,-1,-1}, b{}, since{}; std::array<int,kCcGroups> sent{-1,-1,-1,-1,-1,-1};
        float personality=0, age=0, sinceAttack=10, growl=0, growlFor=0, key=.3f; int note=-1; uint32_t attack=0; bool active=false; };
    std::array<Player,kPlayers> players{}; std::array<Curve,kCcGroups> common{};
    float expression=-1.f, silence=10.f, phrase=0.f;

    static float blend(float dt,float tau){ return tau<=1e-4f?1.f:1.f-std::exp(-dt/tau); }
    static float swing(float speed){ return 12.f*std::pow(.4f/12.f,std::clamp(speed,0.f,1.f)); }
    static float ramp(float x){ x=std::clamp(x,0.f,1.f); return x*x*(3.f-2.f*x); }

    std::array<int,kCcGroups> player(int i,float dt,bool active,const MotorNote& n,const MotorSettings& s,const std::array<float,kCcGroups>& shared){
        auto& p=players[size_t(i)]; std::array<int,kCcGroups> out; out.fill(-1);
        std::array<float,kCcGroups> move{};
        for(int k=0;k<kCcGroups;++k){ const float c=std::clamp(s.coupling,0.f,1.f);
            const float own=p.noise[size_t(k)].advance(dt,swing(s.p[size_t(k)].speed)); // keeps time for resting players too
            move[size_t(k)]=std::clamp(((1.f-c)*own+c*shared[size_t(k)])/std::sqrt((1.f-c)*(1.f-c)+c*c),-1.f,1.f)*(n.lead?1.f:.8f); }
        if(!active){ p.active=false; p.note=-1; p.a.fill(-1.f); p.sent.fill(-1); return out; }
        p.active=true; p.age+=dt; p.sinceAttack+=dt;
        const bool struck=n.note>=0 && (n.note!=p.note || (n.attack && p.attack && n.attack!=p.attack));
        if(n.note<0 && p.note>=0) p.age=0;
        if(struck) strike(p,n,s);
        p.note=n.note; if(n.attack) p.attack=n.attack;
        const float e=expression;
        auto dep=[&](int k){ return s.p[size_t(k)].expression*(e-.5f); };
        std::array<float,kCcGroups> x{};
        {   // Vibrato depth: starts late, opens with the note and the phrase.
            const auto& q=s.p[VibDepth]; const float level=std::clamp(.6f+(e-.6f)*q.expression,0.f,1.f);
            const float base=s.vibLow+(s.vibHigh-s.vibLow)*std::pow(level,std::clamp(s.vibCurve,.2f,5.f));
            const float after=p.age-s.onset*(1.f+.2f*p.personality*q.intensity);
            const float open=n.note<0?0.f:ramp(after/.6f)*(.85f+.15f*ramp(after/3.f));
            const float line=1.f+q.intensity*(.35f*move[VibDepth]+.1f*ramp(phrase/8.f));
            x[VibDepth]=base*open*line*std::clamp(.6f+s.styleDepth/75.f,.6f,1.f)*(n.lead?1.f:1.f-.25f*q.intensity);
        }
        { const auto& q=s.p[VibRate]; x[VibRate]=std::clamp((s.styleRate-4.f)/3.f,0.f,1.f)+q.intensity*(.28f*move[VibRate]+.12f*p.personality)+.4f*dep(VibRate); }
        { const auto& q=s.p[DynPitch]; x[DynPitch]=.5f+q.intensity*(.4f*move[DynPitch]+.1f*p.personality)+.8f*dep(DynPitch); }
        { const auto& q=s.p[Breath]; x[Breath]=.4f+q.intensity*(.55f*move[Breath]+.1f*p.personality)+.6f*dep(Breath); }
        x[Growl]=n.note>=0 && p.age<p.growlFor ? p.growl : 0.f;
        x[KeyNoise]=p.key;
        for(int k=0;k<kCcGroups;++k){ const auto& q=s.p[size_t(k)]; p.since[size_t(k)]+=dt;
            const float target=std::clamp(x[size_t(k)],0.f,1.f);
            if(p.a[size_t(k)]<0.f){ p.a[size_t(k)]=p.b[size_t(k)]=target; }
            const float w=blend(dt,std::max(0.f,q.smoothMs)*.0005f); // two equal stages
            p.a[size_t(k)]+=(target-p.a[size_t(k)])*w; p.b[size_t(k)]+=(p.a[size_t(k)]-p.b[size_t(k)])*w;
            if(!q.on){ p.sent[size_t(k)]=-1; continue; }
            int lo,hi; steps(q.lo,q.hi,lo,hi);
            const float lof=std::min(q.lo,q.hi)*127.f, hif=std::max(q.lo,q.hi)*127.f, want=lof+(hif-lof)*p.b[size_t(k)];
            int v=p.sent[size_t(k)];
            // Hysteresis and a pause between messages keep the MIDI port quiet.
            if(v<lo || v>hi || (std::abs(want-float(v))>.6f && p.since[size_t(k)]>=.03f)){ v=std::clamp(int(std::lround(want)),lo,hi); if(v!=p.sent[size_t(k)]) p.since[size_t(k)]=0.f; }
            out[size_t(k)]=p.sent[size_t(k)]=v;
        }
        return out;
    }
    void strike(Player& p,const MotorNote& n,const MotorSettings& s){
        const float fast=1.f-std::clamp((p.sinceAttack-.08f)/.4f,0.f,1.f), vel=float(n.velocity)/127.f;
        // Growl is an event: only heated notes may get one, and it fades again.
        const auto& g=s.p[Growl]; const float w=.6f*std::clamp(g.expression,0.f,1.f), heat=std::clamp(((1.f-w)*vel+w*expression-.66f)/.34f,0.f,1.f);
        const float chance=p.rng.unit(), size=p.rng.unit(), length=p.rng.unit();
        const bool yes=chance<g.intensity*heat*(n.lead?1.f:.35f);
        p.growl=yes?.35f+.65f*heat*size:0.f; p.growlFor=yes?.35f+1.2f*length:0.f;
        // Key noise is chosen per key action and rests in between. The controller
        // arrives just after the attack, so it colours the following key actions.
        const auto& q=s.p[KeyNoise]; p.key=.3f+.25f*fast*q.intensity*2.f+.5f*q.intensity*p.rng.bipolar()+.5f*q.expression*(expression-.5f);
        p.age=0; p.sinceAttack=0;
    }
};
}
