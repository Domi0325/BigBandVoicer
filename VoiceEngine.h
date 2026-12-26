#pragma once
// v0.3.5a section engine: stable physical players, exact note ownership,
// independent sustain and independent lead. No JUCE, no allocation, no clock
// other than the absolute sample time passed in by the caller.
//
// Usage per block:  setSettings(s,t0);
//   for each distinct sample position t: advance(t); noteOn/noteOff...; commit(t);
//   finally advance(lastSampleOfBlock).  Drain events() after each call.
//
// Ownership: input keys are tracked per (MIDI channel, pitch). A sounding voice
// belongs to exactly one source key. It is left completely alone while that key
// stays held and selected, whatever the other keys do.
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include "SectionRouting.h"

namespace bbv {

// How the melody key is found. Independent of which instrument plays it.
// KeyboardSplit and InputChannel need no musical guess. HighestHeld without
// 'detect' is the exact v0.3.5a rule set; everything else uses classifyDetect().
enum class LeadStrategy : int { HighestHeld=0, KeyboardSplit=1, InputChannel=2, LowestHeld=3, Intelligent=4, Pianist=5 };
// Octave placement of newly struck harmony relative to the sounding lead.
enum class HarmonyPosition : int { Auto=0, Above=1, Below=2, Around=3 };

struct EngineSettings {
    int section=0;
    bool sustain=false, lead=false;
    LeadStrategy strategy=LeadStrategy::HighestHeld;
    int splitNote=72, leadInputChannel=1;    // later strategies; channel is 0-based
    int leadRole=0;                          // index into the section, high to low
    int mode=0, style=1;                     // same meaning as v0.3.4 parameters
    bool fill=true, smart=true, legato=true, range=true, retrigger=true;
    bool soloLead=false;                     // v0.3.4 "Lead Instrument Mode"
    int64_t soloOverlap=0;                   // samples
    int64_t leadOverlap=0;                   // melody overlap tolerance, samples
    int64_t settle=0;                        // chord settle window, samples (0 = off)
    int64_t chordWindow=0;                   // strikes this close are one chord gesture
    // v0.3.7
    bool detect=false;                       // intelligent chord / legato separation
    int minChord=2;                          // keys (lead included) that make a chord
    int64_t simultaneous=0;                  // closer than this is never a legato
    int64_t melodyMemory=0;                  // how long the last melody note still guides
    bool splitBelow=false;                   // KeyboardSplit: lead zone is below the split
    HarmonyPosition position=HarmonyPosition::Auto;
    std::array<Range,kPlayers> ranges=defaultRanges;
};

struct EngineEvent {
    enum Type : uint8_t { NoteOff, NoteOn, Deactivated, Activated } type;
    int player, pitch, velocity;
    bool solo;
    int64_t time;
};

class VoiceEngine {
public:
    enum class Role : uint8_t { None, Uncommitted, Lead, Suspended, Pending, Harmony };
    struct Voice {
        int pitch=-1, source=-1;
        uint32_t token=0;        // strike of the source key that this voice answers
        uint32_t generation=0;   // +1 for every real attack, never otherwise
        int64_t onset=0;         // sample time of that attack
        bool fill=false;         // octave doubling rather than the played key
    };

    VoiceEngine(){ clearKeys(); }

    const Voice& voice(int player) const { return voices[size_t(player)]; }
    const EngineSettings& settings() const { return cfg; }
    // Key indexes are MIDI pitches; +128 marks keys of a separate lead channel,
    // so lead and harmony may hold the same pitch.
    Role role(int key) const { return keys[size_t(key)].role; }
    int leadKey() const { return lead<0?-1:lead&127; }
    int leadPlayer() const { return cfg.lead ? rolePlayer(cfg.leadRole) : -1; }
    // Who counts as lead for dynamics, also while independent lead is off.
    int performanceLead() const { return rolePlayer(cfg.leadRole); }
    unsigned activeMask() const { return sectionMask(cfg.section); }
    // Times a held common tone had to move because a new top note was out of
    // range for every free player. The only documented exception to sustain.
    uint32_t commonToneExceptions() const { return exceptions; }
    uint32_t droppedEvents() const { return overflow; }
    const EngineEvent* begin() const { return out.data(); }
    const EngineEvent* end() const { return out.data()+outCount; }
    void clearEvents(){ outCount=0; }

    // Forget everything silently (the caller has already ended all notes).
    void reset(const EngineSettings& s){
        cfg=sane(s); clearKeys(); 
        for(auto& v:voices){ v.pitch=v.source=-1; v.fill=false; }
    }
    // Take over notes that already sound (hand-over from the v0.3.4 path).
    void adoptKey(int pitch,uint16_t channels,int velocity,int64_t t){
        for(int c=0;c<16;++c) if(channels>>c&1){ auto& k=keys[size_t(keyIndex(c,pitch))];
            if(!k.held){ k.held=true; k.role=Role::Uncommitted; k.velocity=velocity; k.token=++tokens; k.time=t; }
            k.mask|=uint16_t(1u<<c); }
    }
    void adoptVoice(int player,int pitch,int64_t t){
        int src=keys[size_t(pitch)].held?pitch:keys[size_t(pitch+128)].held?pitch+128:-1;
        for(int k=kKeys-1;k>=0 && src<0;--k) if(keys[size_t(k)].held && (k&127)%12==pitch%12) src=k;
        auto& v=voices[size_t(player)];
        v.pitch=pitch; v.source=src; v.token=src>=0?keys[size_t(src)].token:0; v.fill=(src&127)!=pitch; v.onset=t; ++v.generation;
    }
    // Classify and voice adopted keys; common notes keep sounding.
    void finishAdoption(int64_t t){ reclassifyAll(t); Plan p=current(); planLead(p); planHarmony(p,t,true,false); apply(p,t); }

    uint16_t inputMask(int pitch) const { return uint16_t(keys[size_t(pitch)].mask|keys[size_t(pitch+128)].mask); }
    int keyVelocity(int pitch) const { return keys[size_t(pitch)].mask?keys[size_t(pitch)].velocity:keys[size_t(pitch+128)].velocity; }

    void setSettings(const EngineSettings& wanted,int64_t t){
        const EngineSettings s=sane(wanted), old=cfg;
        const bool sectionChanged=s.section!=old.section;
        const bool leadChanged=s.lead!=old.lead || s.leadRole!=old.leadRole || s.strategy!=old.strategy
            || s.splitNote!=old.splitNote || s.leadInputChannel!=old.leadInputChannel || s.splitBelow!=old.splitBelow;
        bool voicingChanged=s.mode!=old.mode || s.style!=old.style || s.fill!=old.fill || s.smart!=old.smart
            || s.range!=old.range || s.soloLead!=old.soloLead || s.sustain!=old.sustain || s.position!=old.position;
        for(int i=0;i<kPlayers;++i) voicingChanged|= s.ranges[size_t(i)].lo!=old.ranges[size_t(i)].lo || s.ranges[size_t(i)].hi!=old.ranges[size_t(i)].hi;
        cfg=s;
        if(!sectionChanged && !leadChanged && !voicingChanged) return;
        // A topology change is applied at once: leaving players are released
        // first, staying players keep a note whose owner is still held.
        const unsigned before=sectionMask(old.section), now=sectionMask(s.section);
        for(int p=0;p<kPlayers;++p) if((before&~now)>>p&1u){ endVoice(p,t); push({EngineEvent::Deactivated,p,0,0,false,t}); }
        for(int p=0;p<kPlayers;++p) if((now&~before)>>p&1u) push({EngineEvent::Activated,p,0,0,false,t});
        settleAt=-1; dirty=dirtyStrike=false;
        if(s.strategy!=old.strategy || s.leadInputChannel!=old.leadInputChannel) relayer();
        if(s.lead!=old.lead || s.strategy!=old.strategy || s.splitNote!=old.splitNote || s.leadInputChannel!=old.leadInputChannel || s.splitBelow!=old.splitBelow || anyUncommitted())
            reclassifyAll(t);
        Plan p=current(); planLead(p); planHarmony(p,t,true,voicingChanged); apply(p,t);
    }

    void noteOn(int channel,int pitch,int velocity){
        auto& k=keys[size_t(keyIndex(channel,pitch))]; const uint16_t bit=uint16_t(1u<<channel);
        // Duplicate strike in one sample position: the off that may follow in the
        // same position belongs to the older note, not to this one.
        if((k.mask&bit) && !(k.seen&bit)) k.duplicate|=bit;
        k.seen|=bit; k.mask|=bit; k.struck=true; k.newVelocity=velocity;
    }
    void noteOff(int channel,int pitch){
        auto& k=keys[size_t(keyIndex(channel,pitch))]; const uint16_t bit=uint16_t(1u<<channel);
        if(k.duplicate&bit){ k.duplicate&=uint16_t(~bit); return; }
        k.mask&=uint16_t(~bit); k.seen|=bit;
    }
    void allOff(int64_t t){
        for(int p=0;p<kPlayers;++p) endVoice(p,t);
        clearKeys();
    }

    void commit(int64_t t){
        std::array<int,kKeys> fresh{}; int n=0;
        bool released=false, uncommittedRelease=false;
        const bool wasSilent=!anyVoice() && !anyHeld();
        for(auto& k:keys) if(k.held && !k.mask && k.releaseAt<=t){ released=true; if(k.role==Role::Uncommitted || (settleAt>=0 && k.role==Role::Harmony && k.sel==Fresh)) uncommittedRelease=true; }
        // A short note inside the settle window must still be heard.
        // it starts now and keeps its played length.
        if(settleAt>=0 && uncommittedRelease){
            for(auto& k:keys) if(k.held && !k.mask && k.releaseAt<0 && (k.role==Role::Uncommitted || (k.role==Role::Harmony && k.sel==Fresh))) k.releaseAt=t+std::max<int64_t>(1,t-k.time);
            settleNow(t);
        }
        const uint32_t oldLeadToken=lead>=0?keys[size_t(lead)].token:0;
        bool vacated=false;
        if(released) for(int i=0;i<kKeys;++i){ auto& k=keys[size_t(i)]; if(!k.held || k.mask || k.releaseAt>t) continue;
            if(k.role==Role::Lead){ lead=-1; vacated=true; }
            if(k.role==Role::Harmony){ dirty=true; vacatedAt[size_t(i&127)]=t; }
            k.held=false; k.role=Role::None; k.sel=Fresh; k.deadline=k.releaseAt=-1;
        }
        bool restruck=false, allRestruck=true;
        for(auto& k:keys) if(k.held){ const bool r=k.struck && cfg.retrigger; restruck|=r; allRestruck&=r;
            if(r){ k.token=++tokens; k.velocity=k.newVelocity; k.time=t; if(k.role==Role::Harmony){dirty=true;dirtyStrike=true;} } }
        // Every held key was played again: this is a new chord, not a held one.
        const bool newChord=restruck && allRestruck;
        for(int i=kKeys-1;i>=0;--i){ auto& k=keys[size_t(i)];
            if(!k.held && k.mask){ k.held=true; k.token=++tokens; k.velocity=k.newVelocity; k.time=t; k.role=Role::None; k.sel=Fresh; k.deadline=-1; fresh[size_t(n++)]=i; }
            else if(k.held && newChord){ if(k.role==Role::Lead) lead=-1; k.role=Role::None; k.deadline=-1; fresh[size_t(n++)]=i; }
            if(k.mask) k.releaseAt=-1;
            k.struck=false; k.seen=k.duplicate=0;
        }
        if(newChord){ chordSize=0; dirty=dirtyStrike=true; }
        if(!released && !restruck && n==0) return;
        if(n) latest=fresh[0];
        if(cfg.soloLead && !cfg.lead){ const int h=heldCount(); if(n && h==2) soloDeadline=t+cfg.soloOverlap; if(h<2) soloDeadline=-1; }

        // From silence the whole chord, lead included, may be collected first.
        // With chord detection a single note always answers at once.
        if(n && cfg.settle>0 && !(cfg.lead && detecting()) && (collecting || wasSilent)){
            for(int i=0;i<n;++i) keys[size_t(fresh[size_t(i)])].role=Role::Uncommitted;
            if(!collecting){ collecting=true; settleAt=t+cfg.settle; }
            return;
        }
        if(n) classify(fresh.data(),n,t);
        if(cfg.lead && lead<0) promote(vacated,oldLeadToken,t);
        const bool now=cfg.settle<=0 || !anyHeld();
        if(dirty && !now && settleAt<0) settleAt=t+cfg.settle;
        Plan p=current(); planLead(p);
        if(dirty && now){ planHarmony(p,t,dirtyStrike,false); clearDirty(); }
        apply(p,t);
    }

    // Process every deadline that is due at or before time t.
    void advance(int64_t t){
        for(int guard=0;guard<512;++guard){
            int64_t due=std::numeric_limits<int64_t>::max();
            if(settleAt>=0) due=settleAt;
            if(soloDeadline>=0) due=std::min(due,soloDeadline);
            for(auto& k:keys){ if(k.deadline>=0) due=std::min(due,k.deadline); if(k.releaseAt>=0) due=std::min(due,k.releaseAt); }
            if(due>t) return;
            bool ends=false; for(auto& k:keys) ends|=k.releaseAt>=0 && k.releaseAt<=due;
            if(ends){ commit(due); continue; }
            for(int i=kKeys-1;i>=0;--i){ auto& k=keys[size_t(i)]; if(k.deadline<0 || k.deadline>due) continue;
                k.deadline=-1; expire(i); }
            if(soloDeadline>=0 && soloDeadline<=due){ soloDeadline=-1; dirty=dirtyStrike=true; }
            if(settleAt>=0 && settleAt<=due) settleNow(due);
            else if(dirty && cfg.settle<=0){ Plan p=current(); planLead(p); planHarmony(p,due,dirtyStrike,false); clearDirty(); apply(p,due); }
            else if(dirty && settleAt<0) settleAt=due+cfg.settle;
        }
    }

private:
    enum Sel : uint8_t { Fresh, Selected, Displaced };
    struct Key {
        uint16_t mask=0, seen=0, duplicate=0; // per input channel
        bool held=false, struck=false;
        Role role=Role::None; Sel sel=Fresh;
        int velocity=0, newVelocity=0;
        uint32_t token=0;
        int64_t time=0, deadline=-1, releaseAt=-1;
        bool gesture=false, late=false; // v0.3.7: struck in the current gesture; joined harmony after waiting
    };
    struct Slot { int pitch=-1, source=-1; bool fill=false; };
    using Plan=std::array<Slot,kPlayers>;

    EngineSettings cfg;
    static constexpr int kKeys=256;
    std::array<Key,kKeys> keys{};
    std::array<Voice,kPlayers> voices{};
    std::array<EngineEvent,256> out{};
    int outCount=0; uint32_t overflow=0;
    uint32_t tokens=0, exceptions=0;
    int lead=-1, latest=-1, chordSize=0;
    int64_t settleAt=-1, soloDeadline=-1, lastStrike=-1;
    bool collecting=false, dirty=false, dirtyStrike=false;
    int64_t gestureStart=-1, melodyTime=-1; bool gestureFromRest=false, gestureChord=false;
    int melodyKey=-1, leadPitch=-1;
    std::array<int64_t,128> vacatedAt=never(); // harmony keys let go since the chord was last complete
    static std::array<int64_t,128> never(){ std::array<int64_t,128> a{}; a.fill(-1); return a; }
    void completeChord(){ chordSize=harmonyCount(); vacatedAt.fill(-1); }
    bool detecting() const { return cfg.detect || cfg.strategy==LeadStrategy::Pianist || cfg.strategy==LeadStrategy::LowestHeld || cfg.strategy==LeadStrategy::Intelligent; }
    bool explicitStrategy() const { return cfg.strategy==LeadStrategy::KeyboardSplit || cfg.strategy==LeadStrategy::InputChannel; }
    int keyIndex(int channel,int pitch) const { return cfg.strategy==LeadStrategy::InputChannel && channel==cfg.leadInputChannel ? pitch+128 : pitch; }
    void relayer(){
        for(int p=0;p<128;++p){ const Key a=keys[size_t(p)], b=keys[size_t(p+128)]; if(!a.held && !b.held) continue;
            keys[size_t(p)]=Key{}; keys[size_t(p+128)]=Key{};
            const auto mask=uint16_t(a.mask|b.mask); const Key& from=a.held?a:b;
            for(int c=0;c<16;++c) if(mask>>c&1){ auto& k=keys[size_t(keyIndex(c,p))]; if(!k.held){ k=from; k.mask=0; k.held=true; k.role=Role::Uncommitted; k.sel=Fresh; k.deadline=k.releaseAt=-1; } k.mask|=uint16_t(1u<<c); }
            for(auto& v:voices) if(v.source>=0 && (v.source&127)==p){ if(!keys[size_t(v.source)].held) v.source^=128; v.token=keys[size_t(v.source)].token; } }
    }

    static EngineSettings sane(EngineSettings s){
        s.section=std::clamp(s.section,0,kSections-1);
        s.leadRole=std::clamp(s.leadRole,0,sections[size_t(s.section)].count-1);
        for(auto& r:s.ranges){ r.lo=std::clamp(r.lo,0,116); r.hi=std::clamp(r.hi,r.lo+11,127); }
        return s;
    }
    int rolePlayer(int role) const { return sections[size_t(cfg.section)].players[size_t(role)]; }
    void push(EngineEvent e){ if(outCount<int(out.size())) out[size_t(outCount++)]=e; else ++overflow; }
    void endVoice(int p,int64_t t){ auto& v=voices[size_t(p)]; if(v.pitch>=0) push({EngineEvent::NoteOff,p,v.pitch,0,false,t}); v.pitch=v.source=-1; v.fill=false; }
    void clearKeys(){ for(auto& k:keys){ const auto keep=k.token; k=Key{}; k.token=keep; } lead=latest=-1; chordSize=0; settleAt=soloDeadline=lastStrike=-1; collecting=dirty=dirtyStrike=false; gestureStart=melodyTime=-1; melodyKey=-1; vacatedAt.fill(-1); gestureChord=gestureFromRest=false; }
    void clearDirty(){ dirty=dirtyStrike=false; }
    bool anyVoice() const { for(auto& v:voices) if(v.pitch>=0) return true; return false; }
    bool anyHeld() const { for(auto& k:keys) if(k.held) return true; return false; }
    bool anyUncommitted() const { for(auto& k:keys) if(k.held && k.role==Role::Uncommitted) return true; return false; }
    int heldCount() const { int n=0; for(auto& k:keys) n+=k.held; return n; }
    int harmonyCount() const { int n=0; for(auto& k:keys) n+=k.held && k.role==Role::Harmony; return n; }
    int harmonyTop() const { for(int i=127;i>=0;--i) if(keys[size_t(i)].held && keys[size_t(i)].role==Role::Harmony) return i; return -1; }
    int seatCount() const { return sections[size_t(cfg.section)].count-(cfg.lead?1:0); }

    // ---- input roles -------------------------------------------------------
    void setHarmony(int i){ auto& k=keys[size_t(i)]; k.role=Role::Harmony; k.sel=Fresh; k.deadline=-1; dirty=dirtyStrike=true; chordSize=std::max(chordSize,harmonyCount()); }
    void setLead(int i){ lead=i; keys[size_t(i)].role=Role::Lead; keys[size_t(i)].deadline=-1; keys[size_t(i)].late=false; }
    void suspendLead(int64_t t){ if(lead<0) return; auto& k=keys[size_t(lead)]; k.role=Role::Suspended; k.deadline=t+cfg.leadOverlap; lead=-1; }

    // Strategies that need no guess: is this key lead by definition?
    bool explicitRole(int i) const {
        return cfg.strategy==LeadStrategy::KeyboardSplit ? (cfg.splitBelow ? i<cfg.splitNote : i>=cfg.splitNote) : i>=128;
    }
    void classify(const int* fresh,int n,int64_t t){ // fresh is sorted high to low
        if(!cfg.lead){ for(int i=0;i<n;++i) setHarmony(fresh[i]); return; }
        if(explicitStrategy()){
            for(int i=n-1;i>=0;--i){ if(!explicitRole(fresh[i])) setHarmony(fresh[i]);
                else { if(lead>=0){ keys[size_t(lead)].role=Role::Suspended; keys[size_t(lead)].deadline=-1; } setLead(fresh[i]); } }
            return;
        }
        if(cfg.strategy==LeadStrategy::Pianist){ classifyPianist(fresh,n,t); return; }
        if(detecting()){ classifyDetect(fresh,n,t); return; }
        const bool gesture=n>=2 || (lastStrike>=0 && t-lastStrike<=cfg.chordWindow);
        lastStrike=t;
        if(!harmonyCount()) chordSize=0;
        const bool chordIntact=harmonyCount()>=chordSize;
        const int top=std::max(lead,harmonyTop());
        int first=0;
        if(fresh[0]>top){
            if(lead>=0){
                // Rolled chord: the earlier note is harmony. Otherwise it is a
                // melody overlap and must not disturb the accompaniment.
                if(t-keys[size_t(lead)].time<=cfg.chordWindow){ const int l=lead; lead=-1; setHarmony(l); }
                else suspendLead(t);
            }
            setLead(fresh[0]); first=1; chordSize=harmonyCount();
        } else if(lead<0 && n==1 && harmonyCount()>0 && chordIntact){
            setLead(fresh[0]); first=1;  // complete chord held, melody goes below its top
        }
        if(first>=n) return;
        if(first==0 && n==1 && lead>=0 && !gesture && chordIntact){
            // One extra key under a held lead: overlap of a falling melody or an
            // added chord tone? The release order tells; decide within the tolerance.
            auto& k=keys[size_t(fresh[0])]; k.role=Role::Pending; k.deadline=t+cfg.leadOverlap; return;
        }
        for(int i=first;i<n;++i) setHarmony(fresh[i]);
        for(int i=0;i<128;++i) if(keys[size_t(i)].role==Role::Pending && t-keys[size_t(i)].time<=cfg.chordWindow) setHarmony(i);
    }
    // ---- v0.3.7 chord detection --------------------------------------------
    // Principles: a lead strike is never delayed; a timer never moves the lead;
    // what the input cannot tell yet is decided by the order of release.
    bool beyond(int a,int b) const { return b<0 || (cfg.strategy==LeadStrategy::LowestHeld ? a<b : a>b); }
    int harmonyEdge() const {
        if(cfg.strategy!=LeadStrategy::LowestHeld) return harmonyTop();
        for(int i=0;i<128;++i) if(keys[size_t(i)].held && keys[size_t(i)].role==Role::Harmony) return i;
        return -1;
    }
    // Which key of a chord is the melody. Highest / Lowest are literal. The
    // Intelligent score is a documented heuristic, not an arranging rule: the top
    // voice is preferred, a key close to the last melody note or clearly accented
    // can win over it, the bottom voice gets a small bonus over inner voices.
    int pick(const int* c,int n,int64_t t) const {
        int hi=c[0], lo=c[0], sum=0; for(int i=0;i<n;++i){ hi=std::max(hi,c[i]); lo=std::min(lo,c[i]); sum+=keys[size_t(c[i])].velocity; }
        if(cfg.strategy==LeadStrategy::LowestHeld) return lo;
        if(cfg.strategy!=LeadStrategy::Intelligent) return hi;
        const bool memory=melodyKey>=0 && t-melodyTime<=cfg.melodyMemory;
        int best=hi, bestScore=-1;
        for(int i=0;i<n;++i){ const int k=c[i], v=keys[size_t(k)].velocity; int score=k==hi?30:k==lo?10:0;
            if(memory){ const int d=std::abs(k-melodyKey); score+=d<=2?24:d<=5?16:d<=9?6:0; }
            if(n>1 && v*(n-1)>=(sum-v)+15*(n-1)) score+=14;
            if(score>bestScore || (score==bestScore && k>best)){ bestScore=score; best=k; } }
        return best;
    }
    // While the chord is incomplete, a new key that lies closer to the tone just
    // let go than to the melody takes over that tone's place.
    bool replaces(int k,int64_t t) const {
        const int melody=lead>=0?lead:t-melodyTime<=cfg.melodyMemory?melodyKey:-1;
        for(int i=0;i<128;++i) if(vacatedAt[size_t(i)]>=0 && t-vacatedAt[size_t(i)]<=cfg.melodyMemory && (melody<0 || std::abs(k-i)<=std::abs(k-melody))) return true;
        return false;
    }
    void suspend(int i,int64_t t){ auto& k=keys[size_t(i)]; k.role=Role::Suspended; k.deadline=t+cfg.leadOverlap; }
    void takeLead(int i,int64_t t){ if(lead>=0 && lead!=i) suspendLead(t); setLead(i); }
    // The current gesture is one chord: choose its melody, the rest accompanies.
    void formChord(int64_t t){
        std::array<int,128> g{}; int n=0; for(int i=127;i>=0;--i) if(keys[size_t(i)].held && keys[size_t(i)].gesture) g[size_t(n++)]=i;
        const int p=pick(g.data(),n,t);
        if(lead>=0 && lead!=p){ if(keys[size_t(lead)].gesture) lead=-1; else suspendLead(t); }
        if(lead!=p){ if(keys[size_t(p)].role==Role::Harmony) dirty=true; setLead(p); }
        for(int i=0;i<n;++i) if(g[size_t(i)]!=p && keys[size_t(g[size_t(i)])].role!=Role::Harmony) setHarmony(g[size_t(i)]);
        gestureChord=true; completeChord();
    }
    void classifyDetect(const int* fresh,int n,int64_t t){
        if(gestureStart<0 || t-gestureStart>cfg.chordWindow){
            gestureStart=t; gestureFromRest=true; gestureChord=false;
            for(auto& k:keys){ gestureFromRest&=!k.held || k.role==Role::None; k.gesture=false; }
        }
        for(int i=0;i<n;++i) keys[size_t(fresh[i])].gesture=true;
        int g=0; int64_t first=t; for(auto& k:keys) if(k.held && k.gesture){ ++g; first=std::min(first,k.time); }
        const bool tight=t-first<=cfg.simultaneous;
        const int harmony=harmonyCount(); if(!harmony) chordSize=0;
        const bool intact=harmony>=chordSize;
        if(!harmony){
            // Two keys close together are a chord when they start from rest or are
            // practically simultaneous. In the middle of a run it takes three.
            if(g>=2 && g>=cfg.minChord && (gestureFromRest || tight || g>=3)){ formChord(t); return; }
            const int p=pick(fresh,n,t); takeLead(p,t);
            for(int i=0;i<n;++i) if(fresh[i]!=p) suspend(fresh[i],t);
            return;
        }
        const bool leadInGesture=lead>=0 && keys[size_t(lead)].gesture;
        if(gestureChord && leadInGesture){ formChord(t); return; }          // rolled chord still arriving
        if(n>=2){
            const int p=pick(fresh,n,t);
            if(n>chordSize && n>=3){ formChord(t); return; }                // a whole new chord over the old one
            const bool takes=lead<0 || (beyond(p,lead) && beyond(p,harmonyEdge()));
            if(takes) takeLead(p,t);
            for(int i=0;i<n;++i) if(!takes || fresh[i]!=p) setHarmony(fresh[i]);
            completeChord(); gestureChord=true; return;
        }
        const int k=fresh[0], edge=harmonyEdge();
        const bool fillsGap=!intact && replaces(k,t);
        if(lead<0){ if(fillsGap || (!intact && !beyond(k,edge))) setHarmony(k); else { setLead(k); completeChord(); } return; }
        if(fillsGap && !beyond(k,lead)){ setHarmony(k); return; }
        if(gestureChord && !beyond(k,edge)){ setHarmony(k); return; }        // staggered harmony change
        if(beyond(k,edge)){ takeLead(k,t); completeChord(); return; }      // melody zone, up or down alike
        if(!intact){ setHarmony(k); return; }                               // replaces a released chord tone
        if(cfg.strategy==LeadStrategy::Intelligent && std::abs(k-lead)<=4){ takeLead(k,t); return; }
        // A key among the harmony while a lead is held: added chord tone or a
        // crossing legato? Wait only for the chord window, not for the tolerance.
        auto& key=keys[size_t(k)]; key.role=Role::Pending; key.deadline=t+cfg.chordWindow;
    }

    // v0.3.8a: pianist's top voice. A lower key must never steal a
    // held upper melody. Separate instrument selection from input pitch.
    // Ambiguous descending overlap is resolved on the old lead's release;
    // a simultaneous/rolled chord or a lower inner voice updates harmony only.
    void classifyPianist(const int* fresh,int n,int64_t t){
        if(gestureStart<0 || t-gestureStart>cfg.chordWindow){
            gestureStart=t;
            gestureFromRest=true;
            for(auto& k:keys){ gestureFromRest&=!k.held || k.role==Role::None; k.gesture=false; }
        }
        for(int i=0;i<n;++i){ auto& k=keys[size_t(fresh[i])]; k.gesture=true; k.late=false; }
        const int old=lead;
        const int top=fresh[0];
        // An existing harmony key is not a new melody strike. If the lead
        // is resting and a lower inner note arrives, keep the lead resting.
        if(lead<0){
            if(top>harmonyTop() || harmonyCount()==0) setLead(top);
        } else if(top>lead){
            takeLead(top,t);
        }
        int group=0, below=0;
        for(int i=0;i<128;++i) if(keys[size_t(i)].held && keys[size_t(i)].gesture){
            ++group; below+=i!=lead;
        }
        const bool leadInGroup=lead>=0 && keys[size_t(lead)].gesture;
        const bool chordGesture=group>=cfg.minChord &&
            (n>=2 || gestureFromRest || (below>=2 && !leadInGroup)
             || (leadInGroup && below>=2));
        if(chordGesture){
            for(int i=0;i<128;++i){
                auto& k=keys[size_t(i)];
                if(k.held && k.gesture && i!=lead && k.role!=Role::Harmony
                   && (lead<0 || i<lead)) setHarmony(i);
            }
            // A new lower chord can overlap the old melody. Remember only
            // its highest candidate; promote only if it is the highest remaining backing key.
            if(old==lead && lead>=0 && !leadInGroup){
                for(int i=127;i>=0;--i){
                    auto& k=keys[size_t(i)];
                    if(i<lead && k.held && k.gesture && k.role==Role::Harmony){ k.late=true; break; }
                }
            }
            completeChord();
        }
        for(int j=0;j<n;++j){
            const int i=fresh[j]; auto& k=keys[size_t(i)];
            if(i==lead || k.role==Role::Harmony) continue;
            if(lead<0 || (harmonyCount()>0 && (i<=harmonyTop() || replaces(i,t)))){
                setHarmony(i);
            } else {
                // A lower note above the backing voices could be the next
                // melody or an extra chord tone. Do not retrigger anything
                // before the old upper key ends or the tolerance expires.
                k.role=Role::Pending; k.deadline=t+cfg.leadOverlap;
            }
        }
        // A new top note inside a confirmed chord gesture makes the earlier
        // top part of that chord. Outside it, the old melody is suspended.
        if(old>=0 && old!=lead && chordGesture && keys[size_t(old)].held
           && keys[size_t(old)].gesture && keys[size_t(old)].role!=Role::Harmony
           && old<lead) setHarmony(old);
    }
    void expirePianist(int i){
        auto& k=keys[size_t(i)];
        if(k.role!=Role::Pending && k.role!=Role::Suspended) return;
        // An expired key above the lead must never become an inner voice.
        if(lead<0 || i>lead) return;
        if(harmonyCount()>0){ setHarmony(i); return; }
        int ready=lead>=0;
        for(int j=0;j<128;++j){ const auto& x=keys[size_t(j)];
            ready+=x.held && (x.role==Role::Pending || x.role==Role::Suspended) && x.deadline<0 && j<lead;
        }
        if(ready>=cfg.minChord) for(int j=0;j<128;++j){
            auto& x=keys[size_t(j)];
            if(x.held && (x.role==Role::Pending || x.role==Role::Suspended) && x.deadline<0 && j<lead) setHarmony(j);
        }
    }
    void promotePianist(bool vacated,uint32_t oldToken,int64_t t){
        // Only undecided melody candidates can resume; established
        // accompaniment must not jump to the lead during a melody rest.
        for(int i=127;i>=0;--i){
            auto& k=keys[size_t(i)];
            if(k.held && (k.role==Role::Pending || k.role==Role::Suspended)
                && i>harmonyTop()){ setLead(i); return; }
        }
        const int edge=harmonyTop();
        if(vacated && edge>=0){
            auto& k=keys[size_t(edge)];
            if(k.late && k.token>oldToken && t-k.time<=cfg.leadOverlap){
                setLead(edge); dirty=true; dirtyStrike=true;
            }
        }
    }

    void expireDetect(int i){
        auto& k=keys[size_t(i)]; const int harmony=harmonyCount();
        if(k.role==Role::Pending){ const int before=chordSize; setHarmony(i); k.late=true; chordSize=before; return; }
        if(k.role!=Role::Suspended) return;
        if(harmony){ if(harmony<seatCount()) setHarmony(i); return; }
        // An old melody note held beyond the tolerance: enough keys for a chord?
        int ready=lead>=0; for(auto& x:keys) ready+=x.held && x.role==Role::Suspended && x.deadline<0;
        if(ready>=cfg.minChord) for(int j=0;j<128;++j) if(keys[size_t(j)].held && keys[size_t(j)].role==Role::Suspended && keys[size_t(j)].deadline<0) setHarmony(j);
    }
    void promoteDetect(bool vacated,uint32_t oldToken,int64_t t){
        int best=-1; for(int i=0;i<128;++i){ auto& k=keys[size_t(i)]; if(k.held && (k.role==Role::Suspended||k.role==Role::Pending) && (best<0 || k.token>keys[size_t(best)].token)) best=i; }
        // A crossing legato that had to be taken for harmony: the old lead ended
        // within the tolerance, so the newer key was the melody after all.
        if(best<0 && vacated) for(int i=0;i<128;++i){ auto& k=keys[size_t(i)]; if(k.held && k.role==Role::Harmony && k.late && k.token>oldToken && t-k.time<=cfg.leadOverlap && (best<0 || k.token>keys[size_t(best)].token)) best=i; }
        if(best<0 && vacated && harmonyCount()==1 && keys[size_t(harmonyTop())].token>oldToken){ best=harmonyTop(); chordSize=0; }
        if(best<0) return;
        if(keys[size_t(best)].role==Role::Harmony) dirty=true;
        setLead(best);
    }

    void expire(int i){
        auto& k=keys[size_t(i)];
        if(!k.held) return;
        if(cfg.lead && cfg.strategy==LeadStrategy::Pianist){ expirePianist(i); return; }
        if(cfg.lead && detecting() && !explicitStrategy()){ expireDetect(i); return; }
        const bool room=harmonyCount()<seatCount();
        if(k.role==Role::Suspended){ if(room) setHarmony(i); }
        else if(k.role==Role::Pending){ if(i>harmonyTop() && !room) k.role=Role::Suspended; else setHarmony(i); }
    }
    // The lead key was released and nothing new replaced it.
    void promote(bool vacated,uint32_t oldToken,int64_t t){
        if(cfg.strategy==LeadStrategy::Pianist){ promotePianist(vacated,oldToken,t); return; }
        if(detecting() && !explicitStrategy()){ promoteDetect(vacated,oldToken,t); return; }
        for(int i=kKeys-1;i>=0;--i){ auto& k=keys[size_t(i)]; if(k.held && (k.role==Role::Suspended||k.role==Role::Pending)){ setLead(i); return; } }
        if(!vacated || cfg.strategy!=LeadStrategy::HighestHeld || harmonyCount()!=1) return;
        const int only=harmonyTop();
        // A single newer key is a continuing melody, not an accompaniment.
        if(keys[size_t(only)].token>oldToken){ setLead(only); dirty=true; chordSize=0; }
    }
    void reclassifyAll(int64_t t){
        std::array<int,kKeys> all{}; int n=0; lead=-1; gestureStart=-1; chordSize=0; collecting=false;
        for(int i=kKeys-1;i>=0;--i){ auto& k=keys[size_t(i)]; if(!k.held) continue; k.role=Role::None; k.sel=Fresh; k.deadline=-1; all[size_t(n++)]=i; }
        if(n) classify(all.data(),n,t);
    }
    void settleNow(int64_t t){
        settleAt=-1;
        if(collecting){ collecting=false;
            std::array<int,kKeys> f{}; int n=0;
            for(int i=kKeys-1;i>=0;--i) if(keys[size_t(i)].held && keys[size_t(i)].role==Role::Uncommitted) f[size_t(n++)]=i;
            if(n) classify(f.data(),n,t);
        }
        Plan p=current(); planLead(p); planHarmony(p,t,dirtyStrike,false); clearDirty(); apply(p,t);
    }

    // ---- voicing -----------------------------------------------------------
    Plan current() const { Plan p; for(size_t i=0;i<p.size();++i) p[i]={voices[i].pitch,voices[i].source,voices[i].fill}; return p; }
    int fit(int note,int player) const {
        if(!cfg.range) return note;
        const auto r=cfg.ranges[size_t(player)];
        while(note>r.hi) note-=12;
        while(note<r.lo) note+=12;
        return note;
    }
    bool inRange(int note,int player) const { return note>=0 && note<=127 && (!cfg.range || (note>=cfg.ranges[size_t(player)].lo && note<=cfg.ranges[size_t(player)].hi)); }
    void planLead(Plan& p) const {
        const int player=leadPlayer(); if(player<0) return;
        if(lead<0) p[size_t(player)]=Slot{}; else p[size_t(player)]={fit(lead&127,player),lead,false};
    }
    bool positioned() const { return cfg.lead && cfg.position!=HarmonyPosition::Auto && leadPitch>=0; }
    bool wrongSide(int q) const { return positioned() && ((cfg.position==HarmonyPosition::Below && q>=leadPitch) || (cfg.position==HarmonyPosition::Above && q<=leadPitch)); }
    int misplaced(int q) const { return wrongSide(q)?8000:0; } // outweighs voice crossing
    int place(int q) const {
        if(cfg.position==HarmonyPosition::Below){ while(q>=leadPitch && q>=12) q-=12; }
        else if(cfg.position==HarmonyPosition::Above){ while(q<=leadPitch && q<=115) q+=12; }
        else { while(q-leadPitch>6 && q>=12) q-=12; while(leadPitch-q>5 && q<=115) q+=12; }
        return q;
    }
    // Best reachable octave for a player when a position is requested.
    int fitPlaced(int q,int player) const {
        if(!positioned()) return fit(q,player);
        int best=-1, cost=0; for(int c=q%12;c<=127;c+=12){ if(!inRange(c,player)) continue; const int x=std::abs(c-q)+misplaced(c); if(best<0||x<cost){best=c;cost=x;} }
        return best<0?fit(q,player):best;
    }

    struct Voicing { std::array<Slot,16> item{}; int n=0; };
    // Insertion sort: stable and, unlike std::stable_sort, never allocates.
    static void sortDown(std::array<Slot,16>& a,int n){
        for(int i=1;i<n;++i){ const Slot x=a[size_t(i)]; int j=i; while(j>0 && a[size_t(j-1)].pitch<x.pitch){ a[size_t(j)]=a[size_t(j-1)]; --j; } a[size_t(j)]=x; }
    }
    // v0.3.4 fill + drop rules, with the owning key remembered per item.
    Voicing voicing(const int* sel,int count,int seats) const {
        Voicing v; for(int i=0;i<count && v.n<seats;++i) v.item[size_t(v.n++)]={sel[i],sel[i],false};
        const int original=v.n;
        auto has=[&](int pitch){ for(int i=0;i<v.n;++i) if(v.item[size_t(i)].pitch==pitch) return true; return false; };
        if(positioned()){
            const int step=cfg.position==HarmonyPosition::Above?12:-12;
            for(int i=0;i<original;++i){ int q=place(v.item[size_t(i)].pitch); v.item[size_t(i)].pitch=-1; for(int o=0;o<3 && has(q) && q+step>=0 && q+step<=127;++o) q+=step; v.item[size_t(i)].pitch=q; }
            if(cfg.fill) for(int dir:{step,-step}) for(int o=1;o<=10 && v.n<seats;++o) for(int i=0;i<original && v.n<seats;++i){
                const int c=v.item[size_t(i)].pitch+dir*o; if(c>=0 && c<=127 && !wrongSide(c) && !has(c)) v.item[size_t(v.n++)]={c,v.item[size_t(i)].source,true}; }
            sortDown(v.item,v.n);
        }
        if(cfg.fill && original>0){
            for(int dir:{-12,12}) for(int o=1;o<=10 && v.n<seats;++o) for(int i=0;i<original && v.n<seats;++i){
                const int c=v.item[size_t(i)].pitch+dir*o;
                if(c>=0 && c<=127 && !has(c)) v.item[size_t(v.n++)]={c,v.item[size_t(i)].source,true};
            }
            sortDown(v.item,v.n);
        }
        auto drop=[&](int i){ if(i<v.n && v.item[size_t(i)].pitch>=12) v.item[size_t(i)].pitch-=12; };
        if(cfg.mode==1) drop(1);
        if(cfg.mode==2) drop(2);
        if(cfg.mode==3){ drop(1); drop(3); }
        sortDown(v.item,v.n);
        return v;
    }
    // Unconstrained assignment: same cost rules as v0.3.4, any section size.
    void assignFresh(const Voicing& v,const int* seat,int seats,Plan& p) const {
        for(int i=0;i<v.n;++i) p[size_t(seat[i])]={fitPlaced(v.item[size_t(i)].pitch,seat[i]),v.item[size_t(i)].source,v.item[size_t(i)].fill};
        std::array<int,kMaxSection> old{}, cur{}, best{};
        for(int i=0;i<seats;++i) old[size_t(i)]=voices[size_t(seat[i])].pitch;
        if((cfg.style>0 || positioned()) && v.n==seats && seats>1){
            int bestCost=std::numeric_limits<int>::max(); bool found=false;
            auto search=[&](auto&& self,int i,int cost)->void{
                if(i==seats){ if(cost<bestCost){bestCost=cost;best=cur;found=true;} return; }
                const int s=v.item[size_t(i)].pitch, who=seat[i];
                for(int q=s%12;q<=127;q+=12){
                    if(!inRange(q,who)) continue;
                    if(seats>4 && !cfg.range && std::abs(q-s)>24) continue; // bounded search
                    if(i==0 && inRange(s,who) && q!=s) continue;
                    int c=cost+(i==0?23:3)*std::abs(q-s)+misplaced(q);
                    if(cfg.smart && old[size_t(i)]>=0) c+=q==old[size_t(i)]?0:12+2*std::abs(q-old[size_t(i)]);
                    if(i){ const int gap=cur[size_t(i-1)]-q; if(gap<0)c+=500-20*gap; if(gap==0)c+=18;
                        c+=4*std::max(0,gap-(cfg.style==2?7:cfg.style==3?16:12));
                        if(q<53 && gap>0 && gap<3)c+=18;
                        if(cfg.style==3 && i==seats-1 && gap<5)c+=12; }
                    if(c>=bestCost) continue;
                    cur[size_t(i)]=q; self(self,i+1,c);
                }
            };
            search(search,0,0);
            if(found) for(int i=0;i<seats;++i) p[size_t(seat[i])].pitch=best[size_t(i)];
        } else if(cfg.smart && v.n>1 && cfg.style==0 && !positioned()){
            std::array<int,kMaxSection> order{0,1,2,3,4,5}, pick=order; int bestCost=1000000;
            do { int cost=0, above=0;
                for(int i=0;i<v.n;++i){ const int q=fit(v.item[size_t(order[size_t(i)])].pitch,seat[i]);
                    cost+=3*std::abs(i-order[size_t(i)]);
                    if(old[size_t(i)]>=0 && old[size_t(i)]!=q) cost+=100+std::abs(old[size_t(i)]-q);
                    if(i>0 && above<q) cost+=12;
                    above=q; }
                if(cost<bestCost){bestCost=cost;pick=order;}
            } while(std::next_permutation(order.begin(),order.begin()+v.n));
            for(int i=0;i<v.n;++i){ const auto& it=v.item[size_t(pick[size_t(i)])]; p[size_t(seat[i])]={fit(it.pitch,seat[i]),it.source,it.fill}; }
        }
    }

    // Which held harmony keys own a seat.
    int select(int seats,bool rebuild,std::array<int,128>& sel){
        auto isH=[&](int i){ return keys[size_t(i)].held && keys[size_t(i)].role==Role::Harmony; };
        int n=0;
        if(!cfg.sustain || rebuild){
            for(int i=127;i>=0;--i) if(isH(i)){ keys[size_t(i)].sel=n<seats?Selected:Displaced; n+=n<seats; }
        } else {
            for(int i=127;i>=0;--i) if(isH(i) && keys[size_t(i)].sel==Selected){ if(n<seats) ++n; else keys[size_t(i)].sel=Displaced; }
            std::array<bool,128> added{};
            for(int i=127;i>=0;--i) if(isH(i) && keys[size_t(i)].sel==Fresh){
                if(n<seats){ ++n; added[size_t(i)]=true; keys[size_t(i)].sel=Selected; continue; }
                int victim=-1; // more keys than players: take over the nearest older one
                for(int k=0;k<128;++k) if(isH(k) && keys[size_t(k)].sel==Selected && !added[size_t(k)] && (victim<0 || std::abs(k-i)<std::abs(victim-i))) victim=k;
                if(victim>=0){ keys[size_t(victim)].sel=Displaced; added[size_t(i)]=true; keys[size_t(i)].sel=Selected; }
                else keys[size_t(i)].sel=Displaced;
            }
            for(int i=127;i>=0 && n<seats;--i) if(isH(i) && keys[size_t(i)].sel==Displaced){ keys[size_t(i)].sel=Selected; ++n; }
        }
        n=0; for(int i=127;i>=0;--i) if(isH(i) && keys[size_t(i)].sel==Selected) sel[size_t(n++)]=i;
        return n;
    }

    void planHarmony(Plan& p,int64_t t,bool strike,bool rebuild){
        std::array<int,kMaxSection> seat{}; int seats=0; const int lp=leadPlayer();
        const auto& sec=sections[size_t(cfg.section)];
        for(int i=0;i<sec.count;++i) if(sec.players[size_t(i)]!=lp) seat[size_t(seats++)]=sec.players[size_t(i)];
        for(int i=0;i<seats;++i) p[size_t(seat[size_t(i)])]=Slot{};
        std::array<int,128> sel{}; const int n=select(seats,rebuild,sel);
        if(lead>=0 && lp>=0){ leadPitch=fit(lead&127,lp); }
        if(!n) return;
        if(cfg.soloLead && !cfg.lead){
            const bool overlap=n==2 && soloDeadline>=0 && t<soloDeadline;
            if(n==1 || overlap){ const int k=overlap && latest>=0 && keys[size_t(latest)].held?latest:sel[0], who=rolePlayer(cfg.leadRole);
                p[size_t(who)]={fit(k,who),k,false}; return; }
        }
        const Voicing full=voicing(sel.data(),n,seats);
        std::array<bool,kMaxSection> keep{}; bool any=false;
        auto pos=[&](int key){ for(int i=0;i<n;++i) if(sel[size_t(i)]==key) return i; return -1; };
        if(cfg.sustain && !rebuild) for(int i=0;i<seats;++i){ const auto& v=voices[size_t(seat[size_t(i)])]; keep[size_t(i)]=v.pitch>=0 && v.source>=0 && pos(v.source)>=0; any|=keep[size_t(i)]; }
        if(!any){ assignFresh(full,seat.data(),seats,p); return; }
        sustainAssign(p,seat,seats,sel,n,full,keep,strike);
    }

    void sustainAssign(Plan& p,const std::array<int,kMaxSection>& seat,int seats,const std::array<int,128>& sel,int n,
                       const Voicing& full,std::array<bool,kMaxSection> keep,bool strike){
        std::array<int,kMaxSection> target{}; // wanted pitch per selected key after drop voicing
        for(int k=0;k<n;++k){ target[size_t(k)]=sel[size_t(k)]; for(int i=0;i<full.n;++i) if(!full.item[size_t(i)].fill && full.item[size_t(i)].source==sel[size_t(k)]) target[size_t(k)]=full.item[size_t(i)].pitch; }
        std::array<int,kMaxSection> cover{}, seatKey{}, seatPitch{}; seatKey.fill(-1); seatPitch.fill(-1);
        for(int i=0;i<seats;++i) if(keep[size_t(i)]){ const auto& v=voices[size_t(seat[size_t(i)])];
            for(int k=0;k<n;++k) if(sel[size_t(k)]==v.source){ seatKey[size_t(i)]=k; ++cover[size_t(k)]; }
            seatPitch[size_t(i)]=v.pitch; }
        std::array<bool,kMaxSection> taken{};
        // Only an octave doubling may give way to a key that needs a player.
        auto spare=[&](int i){ return voices[size_t(seat[size_t(i)])].fill && cover[size_t(seatKey[size_t(i)])]>1; };
        // Documented exception: a new top note no free player can reach.
        if(!cover[0]){
            bool reachable=false; int who=-1;
            for(int i=0;i<seats;++i){ if(!inRange(target[0],seat[size_t(i)])) continue;
                if(!keep[size_t(i)] || spare(i)) reachable=true;
                else if(who<0 || std::abs(seatPitch[size_t(i)]-target[0])<std::abs(seatPitch[size_t(who)]-target[0])) who=i; }
            if(!reachable && who>=0){ --cover[size_t(seatKey[size_t(who)])]; keep[size_t(who)]=false; seatKey[size_t(who)]=0; seatPitch[size_t(who)]=target[0]; cover[0]=1; taken[size_t(who)]=true; ++exceptions; }
        }
        std::array<int,kMaxSection> open{}; int opens=0;
        for(int k=0;k<n;++k) if(!cover[size_t(k)]) open[size_t(opens++)]=k;
        if(opens){
            auto bestKey=seatKey, bestPitch=seatPitch; int bestCost=std::numeric_limits<int>::max();
            auto search=[&](auto&& self,int d,int cost)->void{
                if(cost>=bestCost) return;
                if(d==opens){ bestCost=cost; bestKey=seatKey; bestPitch=seatPitch; return; }
                const int k=open[size_t(d)], want=target[size_t(k)];
                for(int i=0;i<seats;++i){
                    if(taken[size_t(i)]) continue;
                    const int was=seatKey[size_t(i)], wasPitch=seatPitch[size_t(i)];
                    if(was>=0 && !spare(i)) continue;  // a held key's own voice never moves
                    const int cur=voices[size_t(seat[size_t(i)])].pitch;
                    if(was>=0) --cover[size_t(was)];
                    taken[size_t(i)]=true; seatKey[size_t(i)]=k;
                    for(int o=-10;o<=10;++o){ const int q=want+12*o;
                        if(!inRange(q,seat[size_t(i)]) || (!cfg.range && o)) continue;
                        int c=cost+std::abs(o)*(k==0?160:40)+(cur>=0?std::min(24,std::abs(q-cur)):6)+(was>=0?60:0)+misplaced(q);
                        for(int j=0;j<seats;++j) if(j!=i && seatPitch[size_t(j)]>=0){ const int other=seatPitch[size_t(j)];
                            if(other==q) c+=35; else if((j<i)==(other<q)) c+=20; }
                        seatPitch[size_t(i)]=q; self(self,d+1,c);
                    }
                    seatPitch[size_t(i)]=wasPitch; seatKey[size_t(i)]=was; taken[size_t(i)]=false;
                    if(was>=0) ++cover[size_t(was)];
                }
            };
            search(search,0,0);
            seatKey=bestKey; seatPitch=bestPitch;
        }
        // Doublings start on key strikes only: letting a key go never triggers a note.
        std::array<bool,kMaxSection> doubled{};
        if(cfg.fill && strike) for(int i=0;i<seats;++i) if(seatKey[size_t(i)]<0){
            const auto& v=voices[size_t(seat[size_t(i)])]; int bestCost=std::numeric_limits<int>::max(), bk=-1, bq=-1;
            for(int k=0;k<n;++k) for(int o=-3;o<=3;++o){ const int q=target[size_t(k)]+12*o;
                if(!inRange(q,seat[size_t(i)]) || (q==v.pitch && !v.fill)) continue; // a released key must stop
                int c=(q==v.pitch?-50:std::abs(o)*4+(o>0?10:0)+(v.pitch>=0?std::min(24,std::abs(q-v.pitch)):0))+misplaced(q);
                for(int j=0;j<seats;++j) if(j!=i && seatPitch[size_t(j)]>=0){ if(seatPitch[size_t(j)]==q) c+=35; else if((j<i)==(seatPitch[size_t(j)]<q)) c+=20; }
                if(c<bestCost){ bestCost=c; bk=k; bq=q; } }
            if(bk>=0){ seatKey[size_t(i)]=bk; seatPitch[size_t(i)]=bq; doubled[size_t(i)]=true; }
        }
        for(int i=0;i<seats;++i) if(seatKey[size_t(i)]>=0){ const auto& v=voices[size_t(seat[size_t(i)])];
            const int src=sel[size_t(seatKey[size_t(i)])];
            const bool same=v.pitch==seatPitch[size_t(i)] && v.source==src;
            p[size_t(seat[size_t(i)])]={seatPitch[size_t(i)],src,same?v.fill:doubled[size_t(i)]}; }
    }

    // ---- lifecycle ---------------------------------------------------------
    void start(int pl,const Slot& s,bool solo,int64_t t){
        auto& v=voices[size_t(pl)]; v.pitch=s.pitch; v.source=s.source; v.token=keys[size_t(s.source)].token; v.fill=s.fill; ++v.generation; v.onset=t;
        push({EngineEvent::NoteOn,pl,s.pitch,std::clamp(keys[size_t(s.source)].velocity,1,127),solo,t});
    }
    void apply(const Plan& p,int64_t t){
        if(lead>=0){ melodyKey=lead&127; melodyTime=t; }
        int sounding=0; for(auto& s:p) sounding+=s.pitch>=0;
        std::array<bool,kPlayers> attack{}, legatoOn{}; std::array<int,kPlayers> oldPitch{};
        for(int i=0;i<kPlayers;++i){ auto& v=voices[size_t(i)]; const auto& s=p[size_t(i)]; oldPitch[size_t(i)]=v.pitch;
            if(s.pitch<0) continue;
            const auto token=keys[size_t(s.source)].token;
            const bool again=v.pitch==s.pitch && v.source==s.source && v.token!=token && cfg.retrigger;
            attack[size_t(i)]=v.pitch!=s.pitch || again;
            if(!attack[size_t(i)]){ v.source=s.source; v.token=token; v.fill=s.fill; continue; } // untouched: same attack, same age
            legatoOn[size_t(i)]=cfg.legato && v.pitch>=0 && !again;
        }
        // v0.3.4 order: overlapping mono-legato ons, then offs, then other ons.
        for(int i=0;i<kPlayers;++i) if(legatoOn[size_t(i)]) start(i,p[size_t(i)],sounding==1,t);
        for(int i=0;i<kPlayers;++i) if(oldPitch[size_t(i)]>=0 && (attack[size_t(i)] || p[size_t(i)].pitch<0)){
            push({EngineEvent::NoteOff,i,oldPitch[size_t(i)],0,false,t});
            if(!legatoOn[size_t(i)]){ voices[size_t(i)].pitch=voices[size_t(i)].source=-1; voices[size_t(i)].fill=false; } }
        for(int i=0;i<kPlayers;++i) if(attack[size_t(i)] && !legatoOn[size_t(i)]) start(i,p[size_t(i)],sounding==1,t);
    }
};
}
