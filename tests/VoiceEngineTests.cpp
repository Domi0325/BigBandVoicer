// Pure engine tests (no JUCE). Every scenario runs through Rig, which plays the
// role of the seven instruments and fails on any double-on, orphan-off, note on
// an inactive player, out-of-range pitch or non-monotonic time.
#include "../VoiceEngine.h"
#include <cstdio>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
using namespace bbv;
static int checks=0, failures=0; static std::string where;
#define CHECK(x) do{++checks; if(!(x)){++failures; if(failures<40)std::cout<<"FAIL "<<where<<"  line "<<__LINE__<<": " #x "\n";}}while(0)
using R=VoiceEngine::Role;
struct Rig {
    VoiceEngine e; EngineSettings s; int64_t t=0, last=0;
    std::array<std::set<int>,kPlayers> on; std::vector<EngineEvent> log; unsigned mask=0xF;
    explicit Rig(EngineSettings x={}){ s=x; e.reset(s); mask=e.activeMask(); }
    void drain(){
        CHECK(e.droppedEvents()==0);
        for(auto& ev:e){ CHECK(ev.time>=last); last=ev.time; log.push_back(ev);
            auto& set=on[size_t(ev.player)];
            if(ev.type==EngineEvent::NoteOn){ CHECK(ev.velocity>=1&&ev.velocity<=127); CHECK(!set.count(ev.pitch)); set.insert(ev.pitch); CHECK(mask>>ev.player&1u);
                if(s.range){ auto r=e.settings().ranges[size_t(ev.player)]; CHECK(ev.pitch>=r.lo&&ev.pitch<=r.hi); } }
            else if(ev.type==EngineEvent::NoteOff){ CHECK(set.count(ev.pitch)); set.erase(ev.pitch); }
            else if(ev.type==EngineEvent::Deactivated){ CHECK(set.empty()); mask&=~(1u<<ev.player); }
            else mask|=1u<<ev.player; }
        e.clearEvents();
        for(int p=0;p<kPlayers;++p){ CHECK(on[size_t(p)].size()<=1); const int v=e.voice(p).pitch; CHECK(v<0?on[size_t(p)].empty():on[size_t(p)].count(v)==1); }
    }
    void at(int64_t when){ t=when; e.advance(t); drain(); }
    // positive = on, negative = off, all in one sample position
    void play(int64_t when,std::vector<int> notes,int vel=90,int ch=0){ at(when); for(int n:notes) if(n>0) e.noteOn(ch,n,vel); else e.noteOff(ch,-n); e.commit(t); drain(); }
    void set(EngineSettings x){ s=x; e.setSettings(s,t); drain(); }
    int p(int player) const { return e.voice(player).pitch; }
    int count() const { int n=0; for(auto& x:on) n+=int(x.size()); return n; }
    size_t mark() const { return log.size(); }
    int events(size_t from,int player) const { int n=0; for(size_t i=from;i<log.size();++i) n+=log[i].player==player && log[i].type<=EngineEvent::NoteOn; return n; }
    int others(size_t from,int player) const { int n=0; for(int i=0;i<kPlayers;++i) if(i!=player) n+=events(from,i); return n; }
};
static EngineSettings base(int section=0){ EngineSettings s; s.section=section; s.sustain=true; s.leadOverlap=2880; s.chordWindow=1680; return s; } // 48k: 60 ms, 35 ms
static constexpr int64_t ms=48;
enum { G3=55,La3=57,B3=59,C4=60,D4=62,E4=64,F4=65,G4=67,A4=69,B4=71,C5=72,D5=74,G5=79 };

static void routing(){ where="routing";
    std::set<int> cc; for(int p=0;p<kPlayers;++p) for(int g=0;g<6;++g) cc.insert(ccFor(p,g));
    CHECK(cc.size()==42 && *cc.begin()==20 && *cc.rbegin()==61);
    for(int g=0;g<6;++g) for(int p=0;p<4;++p) CHECK(ccFor(p,g)==20+g*4+p);
    const int counts[]={4,4,4,5,5,5,6,6}; const std::vector<int> wide{C5,G4,E4,C4,La3,G3};
    for(int sec=0;sec<kSections;++sec) for(int sustain=0;sustain<2;++sustain) for(int style=0;style<4;++style) for(int mode=0;mode<4;++mode){
        auto s=base(sec); s.sustain=sustain; s.style=style; s.mode=mode; Rig r(s); CHECK(sections[size_t(sec)].count==counts[sec]);
        r.play(0,{C4,E4,G4}); CHECK(r.count()==counts[sec]);            // fill: everyone plays
        for(int p=0;p<kPlayers;++p) CHECK((r.p(p)>=0)==bool(sectionMask(sec)>>p&1u));
        r.play(100,{-C4,-E4,-G4}); CHECK(r.count()==0);
        r.play(200,wide); CHECK(r.count()==counts[sec]); r.play(300,{-C5,-G4,-E4,-C4,-La3,-G3}); CHECK(r.count()==0);
        s.fill=false; r.set(s); r.play(400,{C4,G4}); CHECK(r.count()==2); r.play(500,{-C4,-G4}); CHECK(r.count()==0);
    }
    // Ordered roles: a natural six-note chord descends through the section.
    for(int sec=6;sec<8;++sec){ auto s=base(sec); s.style=1; Rig r(s); r.play(0,wide); int prev=128; for(int i=0;i<6;++i){ int q=r.p(sections[size_t(sec)].players[size_t(i)]); CHECK(q<=prev); prev=q; } }
}
static void sustainHeld(){ where="sustain";
    // Owner example: only the upper voice moves.
    for(int64_t gap:{int64_t(0),ms,10*ms,30*ms}) for(int style=0;style<4;++style) for(int mode=0;mode<4;++mode){ auto s=base(); s.style=style; s.mode=mode;
        Rig r(s); r.play(0,{G4,E4,C4,G3}); std::array<uint32_t,7> g{}; std::array<int,7> was{}; for(int i=0;i<7;++i){g[size_t(i)]=r.e.voice(i).generation;was[size_t(i)]=r.p(i);}
        int mover=-1; for(int i=0;i<4;++i) if(r.e.voice(i).source==G4) mover=i;
        auto m=r.mark(); if(gap==0) r.play(48000,{-G4,A4}); else { r.play(48000,{-G4}); r.play(48000+gap,{A4}); }
        CHECK(r.others(m,mover)==0); CHECK(r.events(m,mover)==2);
        for(int i=0;i<4;++i) if(i!=mover){ CHECK(r.e.voice(i).generation==g[size_t(i)]); CHECK(r.p(i)==was[size_t(i)]); CHECK(r.e.voice(i).onset==0); }
        // overlap (new key first): the sounding voice next to it moves, once
        m=r.mark(); r.play(96000,{B4}); r.play(96000+5*ms,{-A4}); CHECK(r.others(m,mover)==0); CHECK(r.events(m,mover)==2);
    }
    // Any held subset stays untouched in every section while the rest changes.
    std::mt19937 rng(7);
    for(int trial=0;trial<6000;++trial){ const int sec=int(rng()%8), n=sections[size_t(sec)].count; auto s=base(sec); s.fill=rng()%2; s.mode=int(rng()%4); s.style=int(rng()%4); s.smart=rng()%2; s.legato=rng()%2;
        std::set<int> chord; while(int(chord.size())<n) chord.insert(48+int(rng()%28)); std::vector<int> v(chord.begin(),chord.end());
        Rig r(s); r.play(0,v); std::vector<int> change; std::set<int> held;
        for(int k:v) if(rng()%2) held.insert(k); else change.push_back(-k);
        std::array<VoiceEngine::Voice,7> b{}; for(int i=0;i<7;++i) b[size_t(i)]=r.e.voice(i);
        const auto ex=r.e.commonToneExceptions(); std::vector<int> add; std::set<int> used=chord; for(size_t i=0;i<change.size();++i){ int k; do k=48+int(rng()%28); while(used.count(k)); used.insert(k); add.push_back(k); }
        const bool same=rng()%2; const auto m=r.mark();
        if(same){ auto x=change; x.insert(x.end(),add.begin(),add.end()); std::shuffle(x.begin(),x.end(),rng); r.play(1000,x); }
        else { int64_t tt=1000; for(int x:change){ r.play(tt,{x}); tt+=int64_t(rng()%(30*ms)); } for(int x:add){ r.play(tt,{x}); tt+=int64_t(rng()%(30*ms)); } }
        if(r.e.commonToneExceptions()==ex) for(int i=0;i<7;++i) if(b[size_t(i)].pitch>=0 && held.count(b[size_t(i)].source)){ CHECK(r.events(m,i)==0); CHECK(r.e.voice(i).generation==b[size_t(i)].generation); CHECK(r.e.voice(i).onset==b[size_t(i)].onset); }
        // every held key is audible (in some octave) through its own voice
        std::set<int> src; for(int i=0;i<7;++i) if(r.p(i)>=0){ src.insert(r.e.voice(i).source); CHECK(r.p(i)%12==r.e.voice(i).source%12); }
        for(int k:held) CHECK(src.count(k)); for(int k:add) CHECK(src.count(k));
    }
    { auto s=base(); s.fill=true; Rig r(s); r.play(0,{C4,E4,G4}); CHECK(r.count()==4); auto m=r.mark(); // release never starts notes
      r.play(1000,{-E4}); for(size_t i=m;i<r.log.size();++i) CHECK(r.log[i].type==EngineEvent::NoteOff); r.play(2000,{-C4}); r.play(3000,{-G4}); CHECK(r.count()==0); }
    { auto s=base(); s.fill=false; Rig r(s); r.play(0,{C4,E4,G4,B4}); auto m=r.mark(); r.play(1000,{C5}); CHECK(r.others(m,A1)==0); CHECK(r.p(A1)==C5); r.play(2000,{-C5}); CHECK(r.p(A1)==B4); CHECK(r.others(m,A1)==0); }
    { auto s=base(2); Rig r(s); r.play(0,{C4,E4,G4}); r.play(1000,{84}); CHECK(r.p(S1)==84); CHECK(r.e.commonToneExceptions()==0||r.count()==4); } // soprano may take the top
    { where="repeat"; auto s=base(); Rig r(s); r.play(0,{C4,E4,G4,C5}); auto m=r.mark(); int who=-1; for(int i=0;i<4;++i) if(r.e.voice(i).source==E4) who=i;
      r.play(1000,{-E4,E4}); CHECK(r.events(m,who)==2); CHECK(r.others(m,who)==0);
      m=r.mark(); r.play(2000,{E4}); CHECK(r.events(m,who)==2); m=r.mark(); r.play(2500,{-E4}); CHECK(r.p(who)<0);
      r.play(3000,{E4}); m=r.mark(); r.play(4000,{E4,-E4}); CHECK(r.events(m,who)==2); CHECK(r.p(who)>=0); // on listed before the older note's off
      s.retrigger=false; r.set(s); m=r.mark(); r.play(5000,{-E4,E4}); CHECK(r.events(m,who)==0); CHECK(r.others(m,who)==0); }
}
static void leadTests(){
    for(int sec=0;sec<kSections;++sec) for(int sustain=0;sustain<2;++sustain) for(int fill=0;fill<2;++fill) for(int role=0;role<sections[size_t(sec)].count;++role){
        where="lead sec="+std::to_string(sec)+" sustain="+std::to_string(sustain)+" fill="+std::to_string(fill)+" role="+std::to_string(role);
        auto s=base(sec); s.sustain=sustain; s.fill=fill; s.lead=true; s.leadRole=role; const int L=sections[size_t(sec)].players[size_t(role)], n=sections[size_t(sec)].count;
        { Rig r(s); r.play(0,{G4}); CHECK(r.count()==1); CHECK(r.p(L)>=0); r.play(1000,{-G4}); CHECK(r.count()==0); } // solo
        Rig r(s); r.play(0,{G4,E4,C4,G3}); CHECK(r.e.leadKey()==G4); CHECK(r.p(L)%12==G4%12); CHECK(r.count()==(fill?n:4));
        int64_t t=48000; const auto m=r.mark(); auto quiet=[&]{ CHECK(r.others(m,L)==0); };
        auto g=[&]{ return r.e.voice(L).generation; }; auto g0=g();
        r.play(t,{-G4,A4}); CHECK(r.e.leadKey()==A4); CHECK(g()==g0+1); quiet();                 // plain change
        r.play(t+=9600,{B4}); CHECK(r.e.leadKey()==B4); r.play(t+=20*ms,{-A4}); CHECK(r.e.leadKey()==B4); CHECK(g()==g0+2); quiet(); // overlap up; old off keeps new
        r.play(t+=9600,{A4}); CHECK(r.e.leadKey()==B4); r.play(t+=20*ms,{-B4}); CHECK(r.e.leadKey()==A4); CHECK(g()==g0+3); quiet(); // overlap down
        r.play(t+=9600,{-A4}); CHECK(r.p(L)<0); quiet();                                        // rest
        r.play(t+=9600,{A4}); CHECK(g()==g0+4); quiet();
        r.play(t+=9600,{-A4,A4}); CHECK(g()==g0+5); quiet();                                    // repeated pitch
        r.play(t+=9600,{-A4}); r.play(t+=20*ms,{A4}); CHECK(g()==g0+6); quiet();
        r.play(t+=9600,{-A4,D4}); CHECK(r.e.leadKey()==D4); quiet();                            // crosses below E4
        r.play(t+=9600,{-D4}); r.play(t+=50*ms,{La3}); CHECK(r.e.leadKey()==La3); quiet();        // below the harmony, detached
        r.play(t+=9600,{C5}); r.play(t+=20*ms,{-La3}); CHECK(r.e.leadKey()==C5); quiet();        // back above, overlapped
        r.play(t+=9600,{D4}); r.play(t+=20*ms,{-C5}); CHECK(r.e.leadKey()==D4); quiet();        // overlapped crossing
        r.play(t+=9600,{-D4,G4}); quiet();
        // real harmony change: E4->F4. Lead untouched, held C4/G3 untouched with sustain.
        const auto h=r.mark(); std::array<VoiceEngine::Voice,7> b{}; for(int i=0;i<7;++i) b[size_t(i)]=r.e.voice(i);
        r.play(t+=9600,{-E4,F4}); CHECK(r.events(h,L)==0); bool f=false; for(int i=0;i<7;++i) f|=r.p(i)>=0&&r.e.voice(i).source==F4; CHECK(f);
        if(sustain) for(int i=0;i<7;++i) if(b[size_t(i)].source==C4||b[size_t(i)].source==G3) CHECK(r.events(h,i)==0);
        // melody and harmony in the same sample
        const auto g1=g(); r.play(t+=9600,{-F4,-G4,E4,A4}); CHECK(r.e.leadKey()==A4); CHECK(g()==g1+1); CHECK(r.e.role(E4)==R::Harmony);
        r.play(t+=9600,{-A4,-E4,-C4,-G3}); CHECK(r.count()==0); r.at(t+96000); CHECK(r.count()==0);
    }
    where="lead full overlap"; { auto s=base(); s.lead=true; Rig r(s); r.play(0,{G4,E4,C4,G3}); auto m=r.mark(); // long overlap, no free seat: harmony stays
        r.play(48000,{A4}); r.at(96000); CHECK(r.others(m,A1)==0); r.play(97000,{-A4}); CHECK(r.e.leadKey()==G4); CHECK(r.others(m,A1)==0); }
    where="lead solo legato"; { auto s=base(6); s.lead=true; Rig r(s); int64_t t=0; int prev=0; for(int k:{C4,D4,E4,G4,F4,D4,G3,C5}){ r.play(t,{k}); if(prev) r.play(t+15*ms,{-prev}); r.at(t+100*ms); CHECK(r.count()==1); CHECK(r.e.leadKey()==k); prev=k; t+=200*ms; } }
    where="rolled chord"; for(int up=0;up<2;++up) for(int settle:{0,20}){ auto s=base(); s.lead=true; s.settle=settle*ms; Rig r(s); std::vector<int> c{G3,C4,E4,G4}; if(!up) std::reverse(c.begin(),c.end());
        int64_t t=0; for(int k:c) r.play(t+=5*ms,{k}); r.at(t+200*ms); CHECK(r.e.leadKey()==G4); CHECK(r.count()==4); if(settle){ int ons=0; for(auto& e:r.log) ons+=e.type==EngineEvent::NoteOn; CHECK(ons==4); CHECK(r.log.front().time==5*ms+settle*ms); } }
    where="lead latency"; { auto s=base(); s.lead=true; s.settle=20*ms; Rig r(s); r.play(0,{G4,E4,C4,G3}); r.play(48000,{-G4,A4}); CHECK(r.log.back().time==48000); CHECK(r.p(A1)==A4); // lead never waits
        r.play(60000,{-E4}); r.play(60000+5*ms,{F4}); auto m=r.mark(); r.at(90000); CHECK(r.mark()-m==2); }
    where="short note in settle"; { auto s=base(); s.settle=30*ms; Rig r(s); r.play(0,{C4}); r.play(10*ms,{-C4}); CHECK(r.count()>0); r.at(100*ms); CHECK(r.count()==0); int64_t a=-1,b=-1; for(auto& e:r.log) (e.type==EngineEvent::NoteOn?a:b)=e.time; CHECK(b-a==10*ms); }
    where="strategies"; { auto s=base(); s.lead=true; s.strategy=LeadStrategy::KeyboardSplit; s.splitNote=C5; Rig r(s); r.play(0,{G4,E4,C4}); CHECK(r.e.leadKey()<0); auto m=r.mark(); r.play(1000,{D5}); CHECK(r.e.leadKey()==D5); r.play(2000,{C5}); CHECK(r.e.leadKey()==C5); r.play(3000,{-C5}); CHECK(r.e.leadKey()==D5); CHECK(r.others(m,A1)==0);
        s.strategy=LeadStrategy::InputChannel; s.leadInputChannel=3; Rig q(s); q.play(0,{G4,E4,C4}); m=q.mark(); q.play(1000,{D4},90,3); CHECK(q.e.leadKey()==D4); CHECK(q.others(m,A1)==0); q.play(2000,{-D4},90,3); CHECK(q.p(A1)<0); CHECK(q.others(m,A1)==0); }
}
static void configSwitch(){ where="config switch";
    for(int a=0;a<8;++a) for(int b=0;b<8;++b) for(int l=0;l<2;++l) for(int sus=0;sus<2;++sus){ auto s=base(a); s.lead=l; s.sustain=sus; Rig r(s); r.play(0,{C5,G4,E4,C4}); std::array<VoiceEngine::Voice,7> v{}; for(int i=0;i<7;++i) v[size_t(i)]=r.e.voice(i);
        r.t=1000; auto m=r.mark(); s.section=b; r.set(s); for(int i=0;i<7;++i) if(!(sectionMask(b)>>i&1u)) CHECK(r.p(i)<0); CHECK(r.count()==sections[size_t(b)].count); if(a==b) CHECK(r.mark()==m);
        r.play(2000,{-C5,-G4,-E4,-C4}); CHECK(r.count()==0); }
}
static void stress(){
    for(uint32_t seed=1;seed<=4000;++seed){ where="stress seed "+std::to_string(seed); std::mt19937 q(seed); auto rnd=[&](int n){return int(q()%uint32_t(n));};
        auto mk=[&]{ EngineSettings s; s.section=rnd(8); s.sustain=rnd(2); s.lead=rnd(2); s.leadRole=rnd(16); s.mode=rnd(4); s.style=rnd(4); s.fill=rnd(4)>0; s.smart=rnd(2); s.legato=rnd(2); s.range=rnd(4)>0; s.retrigger=rnd(4)>0; s.soloLead=rnd(3)==0; s.soloOverlap=rnd(4000); s.leadOverlap=rnd(6000); s.settle=rnd(2)*rnd(1440); s.chordWindow=1680; if(rnd(5)==0) s.ranges[S1]={60,60}; s.strategy=LeadStrategy(rnd(8)==0?1+rnd(2):0); return s; };
        Rig r(mk()); std::multiset<std::pair<int,int>> held; int64_t t=0; // valid stream: every on gets its own off
        for(int i=0;i<150;++i){ t+=rnd(3)?rnd(400):rnd(9000); r.at(t); const int kind=rnd(40);
            if(kind==0) r.set(mk()); else if(kind==1){ r.e.allOff(t); r.drain(); CHECK(r.count()==0); held.clear(); }
            else { const int n=1+rnd(5); for(int j=0;j<n;++j){ const int ch=rnd(6)?0:rnd(16);
                if(!held.empty()&&rnd(2)){ auto it=held.begin(); std::advance(it,rnd(int(held.size()))); r.e.noteOff(it->first,it->second); held.erase(it); }
                else { const int k=rnd(20)?40+rnd(45):rnd(128); r.e.noteOn(ch,k,1+rnd(127)); held.insert({ch,k}); if(rnd(15)==0){ r.e.noteOff(ch,k); held.erase(held.find({ch,k})); } } }
                r.e.commit(t); r.drain(); }
        }
        r.at(t+=1); for(auto& h:held) r.e.noteOff(h.first,h.second); r.e.commit(t); r.drain(); r.at(t+200000);
        CHECK(r.count()==0);
        // and the engine is still usable
        auto s=base(); r.set(s); r.play(t+300000,{C4,E4,G4,C5}); CHECK(r.count()==4); r.play(t+300100,{-C4,-E4,-G4,-C5}); CHECK(r.count()==0);
    }
}
static void legacyEquivalence();
int main(){ routing(); sustainHeld(); leadTests(); configSwitch(); stress(); legacyEquivalence();
    std::printf("VoiceEngine: %d checks, %d failures\n",checks,failures); return failures!=0; }

// With both modes off and four players, assignment equals the v0.3.4 arranger.
#include "../Arranger.h"
static void legacyEquivalence(){ where="arranger equivalence"; std::mt19937 q(3);
    for(int i=0;i<20000;++i){ auto s=base(); s.sustain=false; s.fill=false; s.style=1+int(q()%3); s.smart=q()%2; s.range=q()%4>0; Rig r(s); std::set<int,std::greater<int>> c; while(c.size()<4) c.insert(36+int(q()%48));
        std::array<int,4> seed{}; int j=0; for(int k:c) seed[size_t(j++)]=k; std::array<int,4> old; old.fill(-1); auto want=arrangeSax(seed,old,s.style,s.range,s.smart); r.play(0,{seed[0],seed[1],seed[2],seed[3]}); for(int p=0;p<4;++p) CHECK(r.p(p)==want[size_t(p)]); }
}
