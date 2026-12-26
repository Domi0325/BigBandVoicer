// v0.3.7: selectable lead, melody rules, chord / legato separation, harmony
// position. Pure engine, same checking rig as VoiceEngineTests.
#include "Rig.h"
static constexpr int64_t ms=48;
enum { E3=52,G3=55,La3=57,B3=59,C4=60,D4=62,E4=64,F4=65,G4=67,A4=69,B4=71,C5=72,D5=74,E5=76,G5=79 };
static EngineSettings base(int section=0,LeadStrategy st=LeadStrategy::HighestHeld){ EngineSettings s; s.section=section; s.sustain=true; s.lead=true; s.detect=true; s.strategy=st; s.leadOverlap=300*ms; s.chordWindow=50*ms; s.simultaneous=15*ms; s.melodyMemory=2000*ms; return s; }
static int lp(const Rig& r){ return r.e.leadPlayer(); }
static void solo(){ for(int sec=0;sec<8;++sec) for(auto st:{LeadStrategy::HighestHeld,LeadStrategy::LowestHeld,LeadStrategy::Intelligent}) for(int role=0;role<sections[size_t(sec)].count;++role){ where="slow legato solo sec "+std::to_string(sec)+" rule "+std::to_string(int(st));
        for(int overlap:{5,40,120,290}){ auto s=base(sec,st); s.leadRole=role; Rig r(s); int64_t t=0; int prev=0, strikes=0; for(int k:{C4,D4,E4,G4,F4,D4,G3,C5,La3,B3,C5,B4,A4,G4}){ const auto m=r.mark(); r.play(t,{k}); ++strikes; CHECK(r.e.leadKey()==k); CHECK(r.log.size()>m && r.log[m].type==EngineEvent::NoteOn && r.log[m].time==t); // answers in the same sample
                if(prev) r.play(t+overlap*ms,{-prev}); r.at(t+650*ms); CHECK(r.count()==1); CHECK(r.others(0,lp(r))==0); prev=k; t+=700*ms; }
            r.play(t,{-prev}); CHECK(r.count()==0); int ons=0; for(auto& e:r.log) ons+=e.type==EngineEvent::NoteOn; CHECK(ons==strikes); } }
    where="settle never delays a single note"; { auto s=base(); s.settle=30*ms; Rig r(s); r.play(0,{C4}); CHECK(r.count()==1&&r.log.back().time==0); r.play(100*ms,{-C4}); }
    where="fast run"; for(int gap:{60,80,110}) { auto s=base(6); Rig r(s); int64_t t=0; int prev=0; for(int i=0;i<40;++i){ const int k=C4+(i*7)%19; r.play(t,{k}); if(prev) r.play(t+15*ms,{-prev}); CHECK(r.e.leadKey()==k); CHECK(r.others(0,S1)==0); prev=k; t+=gap*ms; } } 
    where="run faster than a wide window"; { auto s=base(6); s.chordWindow=150*ms; Rig r(s); r.play(0,{C4}); int prev=C4; int64_t t=400*ms; for(int k:{D4,E4,F4,G4,A4,G4,F4,E4}){ r.play(t,{k}); r.play(t+20*ms,{-prev}); CHECK(r.others(0,S1)==0); prev=k; t+=90*ms; } } }
static void chords(){ for(int min=2;min<=5;++min) for(int n=1;n<=4;++n) for(int roll:{0,3,12}) for(int up=0;up<2;++up){ where="chord activation min "+std::to_string(min)+" notes "+std::to_string(n)+" roll "+std::to_string(roll); auto s=base(6); s.minChord=min; Rig r(s); std::vector<int> c{C4,E4,G4,C5}; c.resize(size_t(n)); if(!up) std::reverse(c.begin(),c.end()); int64_t t=0; for(int k:c){ r.play(t,{k}); t+=roll*ms; } r.at(200*ms); const bool chord=n>=min; CHECK(r.count()==(chord?6:1)); if(chord) CHECK(r.e.leadKey()==*std::max_element(c.begin(),c.end())); for(int k:c) r.play(300*ms,{-k}); CHECK(r.count()==0); }
    where="slowly built chord joins after the tolerance"; { auto s=base(6); Rig r(s); r.play(0,{C4}); r.play(200*ms,{E4}); r.at(499*ms); CHECK(r.count()==1); r.at(501*ms); CHECK(r.count()==6&&r.e.leadKey()==E4&&r.e.role(C4)==VoiceEngine::Role::Harmony); }
    where="tolerance 0 and 1000"; for(int tol:{0,1000}){ auto s=base(6); s.leadOverlap=tol*ms; Rig r(s); r.play(0,{C4}); r.play(200*ms,{D4}); r.at(1100*ms); CHECK(r.count()==(tol?1:6)); r.at(1300*ms); CHECK(r.count()==6); CHECK(r.e.leadKey()==D4); }
    where="chord to chord, overlapped"; { auto s=base(3); s.fill=false; Rig r(s); r.play(0,{C4,E4,G4,B4}); CHECK(r.e.leadKey()==B4); r.play(1000*ms,{La3,D4,F4,A4}); CHECK(r.e.leadKey()==A4); r.play(1030*ms,{-C4,-E4,-G4,-B4}); CHECK(r.e.leadKey()==A4); std::set<int> src; for(int p=0;p<7;++p) if(r.p(p)>=0) src.insert(r.e.voice(p).source); CHECK(src==std::set<int>({La3,D4,F4,A4})); }
    where="chord to chord, detached and same sample"; for(int gap:{0,8}){ auto s=base(); s.fill=false; Rig r(s); r.play(0,{C4,E4,G4,B4}); if(gap){ r.play(1000*ms,{-C4,-E4,-G4,-B4}); r.play((1000+gap)*ms,{B3,D4,F4,A4}); } else r.play(1000*ms,{-C4,-E4,-G4,-B4,B3,D4,F4,A4}); CHECK(r.e.leadKey()==A4&&r.count()==4); } }
static void overHarmony(){ for(int sec=0;sec<8;++sec) for(auto st:{LeadStrategy::HighestHeld,LeadStrategy::Intelligent}) for(int fill=0;fill<2;++fill) for(int role=0;role<sections[size_t(sec)].count;++role){ where="lead over held chord sec "+std::to_string(sec)+" rule "+std::to_string(int(st))+" fill "+std::to_string(fill)+" role "+std::to_string(role); auto s=base(sec,st); s.fill=fill; s.leadRole=role; Rig r(s); const int L=lp(r); r.play(0,{G3,C4,E4,G4}); CHECK(r.e.leadKey()==G4); int64_t t=1000*ms; auto m=r.mark(); int prev=G4;
        for(int k:{A4,B4,C5,B4,A4,G4,F4,G4,C5,F4,E5,A4}) for(int again=0;again<1;++again){ const auto x=r.mark(); r.play(t,{k}); CHECK(r.e.leadKey()==k); CHECK(r.log.size()>x&&r.log[x].time==t); r.play(t+200*ms,{-prev}); r.at(t+600*ms); prev=k; t+=700*ms; } // up and down with 200 ms overlap, no waiting
        CHECK(r.others(m,L)==0);
        const auto g=r.e.voice(L).generation; r.play(t,{-prev,prev}); CHECK(r.e.voice(L).generation==g+1); r.play(t+=300*ms,{-prev}); r.play(t+=300*ms,{prev}); CHECK(r.e.voice(L).generation==g+2); CHECK(r.others(m,L)==0); // repeats
        r.play(t+=300*ms,{-prev}); CHECK(r.p(L)<0); r.play(t+=300*ms,{D4}); CHECK(r.e.leadKey()==D4); CHECK(r.others(m,L)==0); r.play(t+=300*ms,{-D4,A4}); CHECK(r.others(m,L)==0); // below the chord top after a rest
        // harmony change under a held lead: only what changed
        std::array<VoiceEngine::Voice,7> b{}; for(int i=0;i<7;++i) b[size_t(i)]=r.e.voice(i); const auto h=r.mark(); r.play(t+=300*ms,{-E4,F4}); CHECK(r.events(h,L)==0); for(int i=0;i<7;++i) if(b[size_t(i)].source==C4||b[size_t(i)].source==G3) CHECK(r.events(h,i)==0);
        r.play(t+=300*ms,{-A4,-F4,-C4,-G3}); r.at(t+3000*ms); CHECK(r.count()==0); }
    where="crossing legato, long overlap, full section"; { auto s=base(); s.fill=false; Rig r(s); r.play(0,{G3,C4,E4,G4}); r.play(1000*ms,{D4}); r.play(1030*ms,{-G4}); CHECK(r.e.leadKey()==D4); CHECK(r.others(r.mark(),A1)==0);
        Rig q(s); q.play(0,{G3,C4,E4,G4}); q.play(1000*ms,{D4}); q.at(1100*ms); q.play(1200*ms,{-G4}); CHECK(q.e.leadKey()==D4); std::set<int> src; for(int p=0;p<4;++p) src.insert(q.e.voice(p).source); CHECK(src==std::set<int>({G3,C4,E4,D4})); } // resolved by release order
    where="intelligent step crossing"; { auto s=base(0,LeadStrategy::Intelligent); Rig r(s); r.play(0,{G3,C4,E4,F4}); const auto m=r.mark(); r.play(1000*ms,{D4}); CHECK(r.e.leadKey()==D4); r.play(1200*ms,{-F4}); CHECK(r.others(m,A1)==0); } }
static void rules(){ where="lowest"; { auto s=base(3,LeadStrategy::LowestHeld); s.leadRole=4; s.fill=false; Rig r(s); r.play(0,{E3,C4,E4,G4}); CHECK(r.e.leadKey()==E3&&r.p(B1)==E3); auto m=r.mark(); r.play(1000*ms,{-E3,G3}); CHECK(r.e.leadKey()==G3); r.play(2000*ms,{50}); CHECK(r.e.leadKey()==50); r.play(2100*ms,{-G3}); CHECK(r.others(m,B1)==0); }
    where="lowest without detect flag"; { auto s=base(0,LeadStrategy::LowestHeld); s.detect=false; Rig r(s); r.play(0,{G3,C4,E4,G4}); CHECK(r.e.leadKey()==G3); }
    where="intelligent choice"; { auto s=base(0,LeadStrategy::Intelligent); s.fill=false; { Rig r(s); r.play(0,{C4,E4,G4,B4}); CHECK(r.e.leadKey()==B4); } // nothing known: top
        { Rig r(s); r.play(0,{E4}); r.play(500*ms,{-E4}); r.at(700*ms); r.e.noteOn(0,C4,60); r.e.noteOn(0,F4,100); r.e.noteOn(0,A4,60); r.e.noteOn(0,D5,60); r.e.commit(700*ms); r.t=700*ms; r.drain(); CHECK(r.e.leadKey()==F4); } // accented and next to the last melody note
        { Rig r(s); r.play(0,{E4}); r.play(500*ms,{-E4}); r.play(4000*ms,{C4,F4,A4,D5}); CHECK(r.e.leadKey()==D5); } } // memory has expired
    where="split below"; { auto s=base(3,LeadStrategy::KeyboardSplit); s.splitNote=C4; s.splitBelow=true; s.leadRole=4; Rig r(s); r.play(0,{E4,G4,C5}); CHECK(r.e.leadKey()<0); auto m=r.mark(); r.play(500*ms,{G3}); CHECK(r.e.leadKey()==G3&&r.p(B1)==G3); r.play(700*ms,{E3}); CHECK(r.e.leadKey()==E3); r.play(900*ms,{-E3}); CHECK(r.e.leadKey()==G3); CHECK(r.others(m,B1)==0); }
    where="lead channel, same pitch as the chord"; { auto s=base(0,LeadStrategy::InputChannel); s.leadInputChannel=1; Rig r(s); r.play(0,{G3,C4,E4}); const auto m=r.mark(); r.play(500*ms,{E4},100,1); CHECK(r.e.leadKey()==E4&&r.p(A1)==E4); CHECK(r.others(m,A1)==0); r.play(700*ms,{-E4},0,1); CHECK(r.p(A1)<0); CHECK(r.others(m,A1)==0); r.play(800*ms,{E4},100,1); r.play(900*ms,{-G3,-C4,-E4}); CHECK(r.count()==1&&r.p(A1)==E4);
        s.strategy=LeadStrategy::HighestHeld; r.set(s); CHECK(r.p(A1)==E4); r.play(1000*ms,{-E4},0,1); CHECK(r.count()==0); } }
static void position(){ for(int sec=0;sec<8;++sec) for(int role=0;role<sections[size_t(sec)].count;++role) for(auto pos:{HarmonyPosition::Above,HarmonyPosition::Below,HarmonyPosition::Around}) for(int style=0;style<4;++style){ where="position "+std::to_string(int(pos))+" sec "+std::to_string(sec)+" role "+std::to_string(role); auto s=base(sec); s.leadRole=role; s.position=pos; s.style=style; Rig r(s); r.play(0,{C4,E4,G4,B4}); const int L=lp(r), ref=r.p(L); CHECK(r.count()==sections[size_t(sec)].count);
        for(int i=0;i<kPlayers;++i) if(i!=L&&r.p(i)>=0){ CHECK((r.p(i)%12==C4%12)||(r.p(i)%12==E4%12)||(r.p(i)%12==G4%12)); const auto rg=s.ranges[size_t(i)]; const int pc=r.p(i)%12; bool possible=false; for(int q=pc;q<=127;q+=12) possible|=q>=rg.lo&&q<=rg.hi&&(pos==HarmonyPosition::Above?q>ref:q<ref); if(pos!=HarmonyPosition::Around&&possible) CHECK(pos==HarmonyPosition::Above?r.p(i)>ref:r.p(i)<ref); }
        const auto m=r.mark(); r.play(1000*ms,{-B4,C5}); r.play(2000*ms,{-C5,A4}); CHECK(r.others(m,L)==0); r.play(3000*ms,{-A4,-C4,-E4,-G4}); CHECK(r.count()==0); }
    where="baritone lead with harmony above"; { auto s=base(4); s.leadRole=4; s.position=HarmonyPosition::Above; Rig r(s); r.play(0,{C4,E4,G4,B4}); for(int i=0;i<kPlayers;++i) if(i!=B1&&r.p(i)>=0) CHECK(r.p(i)>r.p(B1)); } }
static void stress(){ for(uint32_t seed=1;seed<=6000;++seed){ where="stress seed "+std::to_string(seed); std::mt19937 q(seed); auto rnd=[&](int n){return int(q()%uint32_t(n));};
        auto mk=[&]{ EngineSettings s; s.section=rnd(8); s.sustain=rnd(3)>0; s.lead=rnd(5)>0; s.detect=rnd(4)>0; s.strategy=LeadStrategy(rnd(6)); s.leadInputChannel=rnd(3); s.splitNote=50+rnd(30); s.splitBelow=rnd(2); s.leadRole=rnd(6); s.mode=rnd(4); s.style=rnd(4); s.fill=rnd(4)>0; s.smart=rnd(2); s.legato=rnd(2); s.range=rnd(5)>0; s.retrigger=rnd(4)>0; s.soloLead=rnd(4)==0; s.leadOverlap=rnd(2)*rnd(48000); s.settle=rnd(2)*rnd(1440); s.chordWindow=rnd(7200); s.simultaneous=720; s.melodyMemory=96000; s.minChord=2+rnd(5); s.position=HarmonyPosition(rnd(4)); return s; };
        Rig r(mk()); std::multiset<std::pair<int,int>> held; int64_t t=0;
        for(int i=0;i<150;++i){ t+=rnd(3)?rnd(400):rnd(20000); r.at(t); const int kind=rnd(30); if(kind==0) r.set(mk()); else if(kind==1){ r.e.allOff(t); r.drain(); CHECK(r.count()==0); held.clear(); }
            else { const int n=1+rnd(5); for(int j=0;j<n;++j){ const int ch=rnd(4)?0:rnd(3); if(!held.empty()&&rnd(2)){ auto it=held.begin(); std::advance(it,rnd(int(held.size()))); r.e.noteOff(it->first,it->second); held.erase(it); } else { const int k=rnd(20)?44+rnd(40):rnd(128); r.e.noteOn(ch,k,1+rnd(127)); held.insert({ch,k}); } } r.e.commit(t); r.drain(); }
            const auto& c=r.e.settings(); if(c.lead){ int leads=0; for(int k=0;k<256;++k) leads+=r.e.role(k)==VoiceEngine::Role::Lead; CHECK(leads<=1); CHECK((r.e.leadKey()>=0)==(leads==1)); } }
        for(auto& h:held) r.e.noteOff(h.first,h.second); r.e.commit(++t); r.drain(); r.at(t+200000); CHECK(r.count()==0); auto s=base(); r.set(s); r.play(t+300000,{C4,E4,G4,C5}); CHECK(r.count()==4); r.play(t+400000,{-C4,-E4,-G4,-C5}); CHECK(r.count()==0); } }

static void pianist(){
    for(int sec=0;sec<8;++sec) for(int role=0;role<sections[size_t(sec)].count;++role){
        auto s=base(sec,LeadStrategy::Pianist); s.leadRole=role; s.leadOverlap=800*ms;
        for(int fill=0;fill<2;++fill){
            s.fill=fill; Rig r(s); int L=lp(r);
            where="pianist: held upper note, lower chord arrives";
            r.play(0,{B4}); auto m=r.mark();
            r.play(500*ms,{G4}); r.play(508*ms,{E4}); r.play(515*ms,{C4});
            CHECK(r.e.leadKey()==B4); CHECK(r.events(m,L)==0);
            CHECK(r.e.role(G4)==R::Harmony&&r.e.role(E4)==R::Harmony&&r.e.role(C4)==R::Harmony);
            r.at(1400*ms); CHECK(r.e.leadKey()==B4); CHECK(r.events(m,L)==0);
            where="pianist: ascending and descending lead over fixed chord";
            m=r.mark(); r.play(1500*ms,{C5}); CHECK(r.e.leadKey()==C5);
            r.play(1700*ms,{-B4}); CHECK(r.others(m,L)==0);
            r.play(2000*ms,{B4}); CHECK(r.e.leadKey()==C5); CHECK(r.others(m,L)==0);
            r.play(2400*ms,{-C5}); CHECK(r.e.leadKey()==B4); CHECK(r.others(m,L)==0);
            r.at(3000*ms); CHECK(r.others(m,L)==0);
            where="pianist: lower chord change does not touch top";
            m=r.mark(); r.play(3100*ms,{-E4,F4}); CHECK(r.e.leadKey()==B4); CHECK(r.events(m,L)==0);
            r.play(4000*ms,{-B4,-F4,-C4,-G4}); r.at(5000*ms); CHECK(r.count()==0);
            where="pianist: chord from rest";
            r.play(6000*ms,{C4,E4,G4,B4}); CHECK(r.e.leadKey()==B4);
            CHECK(r.count()==(fill?sections[size_t(sec)].count:std::min(4,sections[size_t(sec)].count)));
            r.play(7000*ms,{-C4,-E4,-G4,-B4}); CHECK(r.count()==0);
        }
    }
    where="pianist: isolated descending legato waits for old upper release";
    { auto s=base(0,LeadStrategy::Pianist); Rig r(s); r.play(0,{C5}); r.play(500*ms,{B4});
      CHECK(r.e.leadKey()==C5); CHECK(r.count()==1); r.play(700*ms,{-C5});
      CHECK(r.e.leadKey()==B4); CHECK(r.count()==1); r.play(900*ms,{-B4}); CHECK(r.count()==0); }
    where="pianist: descending overlap entire new chord";
    { auto s=base(3,LeadStrategy::Pianist); s.fill=false; Rig r(s);
      r.play(0,{C4,E4,G4,B4}); r.play(1000*ms,{La3,D4,F4,A4});
      CHECK(r.e.leadKey()==B4); r.play(1030*ms,{-C4,-E4,-G4,-B4}); CHECK(r.e.leadKey()==A4);
      r.play(1500*ms,{-La3,-D4,-F4,-A4}); CHECK(r.count()==0); }
    where="pianist: new chord entirely below old harmony top";
    { auto s=base(3,LeadStrategy::Pianist); s.fill=false; Rig r(s);
      r.play(0,{C4,E4,G4,B4}); r.play(1000*ms,{E3,G3,La3,B3});
      CHECK(r.e.leadKey()==B4); r.play(1030*ms,{-C4,-E4,-G4,-B4}); CHECK(r.e.leadKey()==B3);
      r.play(1500*ms,{-E3,-G3,-La3,-B3}); CHECK(r.count()==0); }
}

int main(){ pianist(); solo(); chords(); overHarmony(); rules(); position(); stress(); std::printf("LeadDetect: %d checks, %d failures\n",checks,failures); return failures!=0; }
