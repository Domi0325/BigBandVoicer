// Whole-plugin tests of the v0.3.5a path in real JUCE.
#include "HostShim.h"
static int checks=0,failures=0; static std::string where;
#define CHECK(x) do{++checks; if(!(x)){++failures; if(failures<40)std::cout<<"FAIL "<<where<<"  line "<<__LINE__<<": " #x "\n";}}while(0)
using juce::MidiMessage;
static MidiMessage on(int k,int v=90,int ch=1){return MidiMessage::noteOn(ch,k,juce::uint8(v));}
static MidiMessage off(int k,int ch=1){return MidiMessage::noteOff(ch,k);}
struct Host {
    Voicer v; double sr; int64_t t=0; std::array<std::set<int>,17> on_; std::vector<Ev> log; std::array<std::map<int,int>,17> cc; std::array<int,17> bend{};
    explicit Host(double r=48000):sr(r){ bend.fill(8192); fakeNowMs=1000; sentCCs.clear(); v.prepareToPlay(sr,512); }
    void set(const char* id,float x){ setParam(v,id,x); }
    void run(int n,std::vector<Ev> in={},bool bypass=false){ for(auto& e:in) e.t+=t; for(auto& e:runBlock(v,t,n,in,bypass)){ log.push_back(e); const int c=e.m.getChannel(), k=e.m.getNoteNumber();
            CHECK(e.t>=t&&e.t<t+n);
            if(e.m.isNoteOn()){ if(!bypass) CHECK(!on_[size_t(c)].count(k)); on_[size_t(c)].insert(k); } else if(e.m.isNoteOff()) on_[size_t(c)].erase(k); else if(e.m.isController()) cc[size_t(c)][e.m.getControllerNumber()]=e.m.getControllerValue(); else if(e.m.isPitchWheel()) bend[size_t(c)]=e.m.getPitchWheelValue(); }
        t+=n; fakeNowMs+=1000.0*n/sr; }
    void tick(){ v.timerCallback(); }
    int sounding() const { int n=0; for(auto& s:on_) n+=int(s.size()); return n; }
    std::set<int> channels() const { std::set<int> r; for(int c=1;c<17;++c) if(!on_[size_t(c)].empty()) r.insert(c); return r; }
    int notesOn(int ch) const { int n=0; for(auto& e:log) n+=e.m.isNoteOn()&&e.m.getChannel()==ch; return n; }
};
static const std::array<std::set<int>,8> expected{{{1,2,3,4},{1,5,2,4},{7,1,2,4},{1,5,2,3,4},{7,1,2,3,4},{7,1,5,2,4},{7,1,5,2,3,4},{1,5,6,2,3,4}}};
static const std::vector<Ev> chord{{0,on(72)},{0,on(67)},{0,on(64)},{0,on(60)}}, chordOff{{0,off(72)},{0,off(67)},{0,off(64)},{0,off(60)}};

static void configs(){ for(int sec=0;sec<8;++sec) for(int modes=0;modes<4;++modes){ where="config "+std::to_string(sec)+" modes "+std::to_string(modes);
        Host h; h.set("section",float(sec)); h.set("indepsustain",float(modes&1)); h.set("indeplead",float(modes>>1)); h.set("organic",1); for(int k=0;k<6;++k) setParam(h.v,"auto"+juce::String(k),1);
        h.run(256,chord); CHECK(h.channels()==expected[size_t(sec)]);
        h.run(64,{{3,MidiMessage::controllerEvent(1,2,77)},{3,MidiMessage::controllerEvent(1,11,78)},{5,MidiMessage::pitchWheel(1,9000)}});
        for(int c=1;c<=7;++c){ const bool a=expected[size_t(sec)].count(c); CHECK((h.cc[size_t(c)].count(2)!=0)==a); CHECK((h.cc[size_t(c)].count(11)!=0)==a); if(a){ CHECK(h.cc[size_t(c)][2]==77); CHECK(h.cc[size_t(c)][11]==78); CHECK(h.bend[size_t(c)]==9000); } }
        sentCCs.clear(); for(int i=0;i<200;++i){ h.run(800); h.tick(); }
        std::set<int> got,want; for(auto& s:sentCCs){ got.insert(s.cc); CHECK(s.channel==1&&s.value>=0&&s.value<=127); } for(int c:expected[size_t(sec)]) for(int g=0;g<6;++g) want.insert(bbv::ccFor(c-1,g)); CHECK(got==want);
        h.run(64,chordOff); CHECK(h.sounding()==0); } }
static void sectionChange(){ where="section change"; for(int a=0;a<8;++a) for(int b=0;b<8;++b) for(int modes=0;modes<4;++modes){ Host h; h.set("section",float(a)); h.set("organic",1); h.set("indepsustain",float(modes&1)); h.set("indeplead",float(modes>>1));
        h.run(64,{{0,MidiMessage::controllerEvent(1,11,99)},{0,MidiMessage::controllerEvent(1,2,98)},{0,MidiMessage::controllerEvent(1,64,127)},{0,MidiMessage::pitchWheel(1,10000)}}); h.run(256,chord); for(int i=0;i<30;++i){h.run(800);h.tick();}
        const size_t m=h.log.size(); h.set("section",float(b)); h.run(256); CHECK(h.channels()==expected[size_t(b)]);
        if(a==b) CHECK(h.log.size()==m);
        for(int c=1;c<=7;++c) if(expected[size_t(b)].count(c)){ CHECK(h.cc[size_t(c)][11]==99); CHECK(h.cc[size_t(c)][2]==98); CHECK(h.bend[size_t(c)]==10000); } else if(expected[size_t(a)].count(c)){ CHECK(h.cc[size_t(c)][64]==0); CHECK(h.bend[size_t(c)]==8192); }
        // joining players get their controllers before their first note
        for(int c=1;c<=7;++c) if(expected[size_t(b)].count(c)&&!expected[size_t(a)].count(c)){ size_t note=0,ctl=0; for(size_t i=m;i<h.log.size();++i) if(h.log[i].m.getChannel()==c){ if(h.log[i].m.isNoteOn()&&!note) note=i; if(h.log[i].m.isControllerOfType(11)) ctl=i; } CHECK(ctl&&note&&ctl<note); }
        sentCCs.clear(); for(int i=0;i<120;++i){h.run(800);h.tick();} for(auto& s:sentCCs){ int owner=-1; for(int p=0;p<7;++p) for(int g=0;g<6;++g) if(bbv::ccFor(p,g)==s.cc) owner=p+1; CHECK(expected[size_t(b)].count(owner)); }
        h.run(64,chordOff); CHECK(h.sounding()==0); }
    where="mode toggles keep common notes"; { Host h; h.run(64,chord); const auto before=h.on_; const size_t m=h.log.size(); h.set("indepsustain",1); h.run(64); CHECK(h.on_==before); for(size_t i=m;i<h.log.size();++i) CHECK(!h.log[i].m.isNoteOnOrOff());
        h.set("indepsustain",0); h.run(64); CHECK(h.on_==before); h.set("indeplead",1); h.run(64); CHECK(h.sounding()==4); h.set("indeplead",0); h.run(64); CHECK(h.sounding()==4); h.run(64,chordOff); CHECK(h.sounding()==0); } }
static void vibratoAge(){ where="vibrato continuity"; Host h; h.set("section",6); h.set("indepsustain",1); h.set("indeplead",1); h.set("organic",1); h.run(256,chord); for(int i=0;i<120;++i){h.run(800);h.tick();}
    std::array<float,7> age{}; std::array<int,7> pitch{}; for(int p=0;p<7;++p){age[size_t(p)]=h.v.organic.players[size_t(p)].age;pitch[size_t(p)]=h.v.engine.voice(p).pitch;}
    h.run(800,{{0,off(72)},{0,on(74)}}); h.tick(); const int L=h.v.engine.leadPlayer(); for(int p=0;p<7;++p){ if(pitch[size_t(p)]<0) continue; const float a=h.v.organic.players[size_t(p)].age; if(p==L) CHECK(a<.1f); else CHECK(a>age[size_t(p)]); }
    const int n=h.notesOn(L+1); h.run(800,{{0,off(74)},{0,on(74)}}); h.tick(); CHECK(h.notesOn(L+1)==n+1); CHECK(h.v.organic.players[size_t(L)].age<.05f); }
static void ccTest(){ where="cc test"; Host h; h.set("cctest",1); auto sweep=[&](int ticks){ sentCCs.clear(); for(int i=0;i<ticks;++i){ fakeNowMs+=16; h.tick(); } std::map<int,std::pair<int,int>> r; for(auto& s:sentCCs){ auto it=r.emplace(s.cc,std::make_pair(127,0)).first; it->second.first=std::min(it->second.first,s.value); it->second.second=std::max(it->second.second,s.value); CHECK(s.channel==1);} return r; };
    auto* choice=dynamic_cast<juce::AudioParameterChoice*>(h.v.params.getParameter("cctarget")); CHECK(choice&&choice->choices.size()==43);
    for(int i=0;i<42;++i){ h.set("cctarget",float(i)); auto r=sweep(400); CHECK(r.size()==1&&r.begin()->first==20+i&&r.begin()->second.first<=1&&r.begin()->second.second>=126); CHECK(choice->choices[i].startsWith("CC"+juce::String(20+i)+" ")); }
    h.set("cctest",0); h.tick(); h.set("cctest",1); h.set("cctarget",42); auto r=sweep(42*3000/16+400); CHECK(r.size()==42); for(auto& x:r) CHECK(x.second.first<=2&&x.second.second>=125);
    fakePort=false; h.set("cctest",0); h.tick(); h.set("cctest",1); sentCCs.clear(); fakeNowMs+=5000; h.tick(); CHECK(sentCCs.empty()); fakePort=true; }
static std::vector<Ev> randomStream(uint32_t seed,int64_t length,std::multiset<int>& held){ std::mt19937 q(seed); auto rnd=[&](int n){return int(q()%uint32_t(n));}; std::vector<Ev> r; int64_t t=0;
    while((t+=rnd(3)?rnd(500):rnd(8000))<length) for(int n=1+rnd(4);n>0;--n){ if(rnd(15)==0) r.push_back({t,MidiMessage::controllerEvent(1,rnd(2)?11:64,rnd(128))}); else if(!held.empty()&&rnd(2)){ auto it=held.begin(); std::advance(it,rnd(int(held.size()))); r.push_back({t,rnd(3)?off(*it):MidiMessage::noteOn(1,*it,juce::uint8(0))}); held.erase(it);} else { const int k=48+rnd(34); r.push_back({t,on(k,1+rnd(127))}); held.insert(k);} } return r; }
static void blockIndependence(){ for(uint32_t seed=1;seed<=250;++seed){ where="block independence "+std::to_string(seed); std::multiset<int> held; const auto in=randomStream(seed,200000,held); std::string ref; const double sr=seed%2?44100:48000;
        for(int mode=0;mode<5;++mode){ Voicer v; std::mt19937 q(seed); auto f=[&](int n){return float(q()%uint32_t(n));}; setParam(v,"section",f(8)); setParam(v,"indepsustain",f(2)); setParam(v,"indeplead",1); setParam(v,"settlems",f(2)*f(31)); setParam(v,"style",f(4)); setParam(v,"mode",f(4)); setParam(v,"fill",f(2)); setParam(v,"jazzattack",1); setParam(v,"preset",f(2)?3.f:21.f); setParam(v,"leader",1+f(6)); v.prepareToPlay(sr,1024);
            std::mt19937 b(99); int64_t t=0; std::string s; while(t<220000){ int n=mode==0?64:mode==1?256:mode==2?512:mode==3?1:1+int(b()%1500); if(mode==3) n=seed<=12?1:33; for(auto& e:runBlock(v,t,n,in)){ s+=std::to_string(e.t); for(int i=0;i<e.m.getRawDataSize();++i) s+=","+std::to_string(e.m.getRawData()[i]); s+="\n"; } t+=n; }
            s.erase(std::find_if(s.rbegin(),s.rend(),[](char c){return c=='\n';}).base(),s.end()); if(mode==0) ref=s; else CHECK(s==ref); if(mode==0) CHECK(s.size()>1000); } } }
static void attack(){ where="attack"; for(int sec=0;sec<8;++sec){ auto vel=[&](float preset,float mix,bool enabled,int v){ Host h; h.set("section",float(sec)); h.set("indepsustain",1); h.set("jazzattack",1); h.set("attackmix",mix); h.set("preset",preset); h.set("amount",0); for(int i=0;i<7;++i) setParam(h.v,"attackon"+juce::String(i),enabled); h.run(64,{{0,on(72,v)},{0,on(67,v)},{0,on(64,v)},{0,on(60,v)}}); std::map<int,int> r; for(auto& e:h.log) if(e.m.isNoteOn()) r[e.m.getChannel()]=e.m.getVelocity(); return r; };
        for(int v:{1,40,90,127}){ for(auto& x:vel(1,0,true,v)) CHECK(x.second==v); for(auto& x:vel(0,1,true,v)) CHECK(x.second==v); for(auto& x:vel(3,1,false,v)) CHECK(x.second==v); }
        auto ballad=vel(3,1,true,90), fast=vel(21,1,true,90); CHECK(int(ballad.size())==bbv::sections[size_t(sec)].count); for(auto& x:ballad){ CHECK(x.second>=1&&x.second<=127); CHECK(x.second<fast[x.first]); CHECK(x.second!=90); }
        { Host h; h.set("section",float(sec)); h.set("indepsustain",1); h.set("jazzattack",1); h.set("preset",3); h.set("attackmix",1); h.set("amount",0); for(int p=0;p<7;++p) setParam(h.v,"attackon"+juce::String(p),float(p==bbv::sections[size_t(sec)].players[1])); h.run(64,chord); for(auto& e:h.log) if(e.m.isNoteOn()) CHECK((e.m.getVelocity()!=90)==(e.m.getChannel()-1==bbv::sections[size_t(sec)].players[1])); } } }
static void safety(){
    where="panic"; for(int cc:{120,123}) for(int sec=0;sec<8;++sec){ Host h; h.set("section",float(sec)); h.set("indeplead",1); h.run(64,chord); h.run(64,{{7,MidiMessage::controllerEvent(1,cc,0)}}); CHECK(h.sounding()==0); h.run(64,{{7,MidiMessage::controllerEvent(1,cc,0)}}); h.run(64,chordOff); h.run(64,chord); CHECK(h.sounding()==bbv::sections[size_t(sec)].count); }
    where="prepare/reset"; for(int e=0;e<2;++e){ Host h; h.set("indepsustain",float(e)); h.run(64,chord); CHECK(h.sounding()==4); h.v.prepareToPlay(48000,512); h.t=0; h.run(64); CHECK(h.sounding()==0); h.run(64,chord); CHECK(h.sounding()==4); if(e){ h.v.reset(); h.run(64); CHECK(h.sounding()==0); } }
    where="bypass"; for(int e=0;e<2;++e){ Host h; h.set("section",e?6.f:0.f); h.set("organic",1); h.run(64,chord); h.run(64,{{5,on(50,90,3)},{6,MidiMessage::controllerEvent(1,11,5)}},true); CHECK(h.sounding()==1&&h.on_[3].count(50)); sentCCs.clear(); for(int i=0;i<20;++i){h.run(800,{},true);h.tick();} CHECK(sentCCs.empty()); h.run(64); CHECK(h.sounding()==0); h.run(64,chordOff); h.run(64,chord); CHECK(h.sounding()==(e?6:4)); h.run(64,chordOff); CHECK(h.sounding()==0); }
    where="mode switch in the same block as a release"; for(int back=0;back<2;++back){ Host h; h.set("indepsustain",float(back)); h.run(64,chord); h.set("indepsustain",float(!back)); h.run(64,{{9,off(72)},{9,off(67)}}); h.set("indepsustain",float(back)); h.run(64); h.run(64,{{0,off(64)},{0,off(60)}}); CHECK(h.sounding()==0); h.set("indepsustain",float(!back)); h.run(64); CHECK(h.sounding()==0); }
    where="CC64 policy"; { Host h; h.set("section",7); h.run(64,{{0,MidiMessage::controllerEvent(1,64,127)}}); for(int c:expected[7]) CHECK(h.cc[size_t(c)][64]==127); h.run(64,chord); h.run(64,chordOff); CHECK(h.sounding()==0); }
    where="random with parameter changes"; for(uint32_t seed=1;seed<=3000;++seed){ std::multiset<int> held; auto in=randomStream(seed,150000,held); Host h; std::mt19937 q(seed*31u); int64_t t=0; const char* ids[]={"section","indepsustain","indeplead","leader","mode","style","fill","smart","legato","range","lead","retrigger","settlems","leadoverlap","sopranolow","sopranohigh","voices","channel","human"};
        while(t<150000){ if(q()%8==0){ auto* p=h.v.params.getParameter(ids[q()%19]); p->setValueNotifyingHost(float(q()%1000)/999.f);} if(q()%150==0){ juce::MemoryBlock b; h.v.getStateInformation(b); Voicer other; other.setStateInformation(b.getData(),int(b.getSize())); setParam(other,"section",float(q()%8)); other.getStateInformation(b); h.v.setStateInformation(b.getData(),int(b.getSize())); }
            const int n=1+int(q()%900); std::vector<Ev> x; for(auto& e:in) if(e.t>=t&&e.t<t+n) x.push_back({e.t-t,e.m}); h.run(n,x); if(q()%4==0) h.tick(); t+=n; }
        std::vector<Ev> x; for(int k:held) x.push_back({0,off(k)}); h.run(64,x); h.run(30000); CHECK(h.sounding()==0); } }
static void state(const char* baselineState){ where="state"; { Voicer v; const std::map<juce::String,float> d{{"section",0},{"indepsustain",0},{"indeplead",0},{"settlems",0},{"retrigger",1},{"sopranolow",56},{"sopranohigh",87},{"cctarget",0},{"voices",4},{"preset",9},{"style",1},{"jazzattack",0}}; for(auto& x:d) CHECK(std::abs(getParam(v,x.first)-x.second)<1e-4f);
        setParam(v,"section",6); setParam(v,"indeplead",1); setParam(v,"sopranohigh",90); setParam(v,"attacktrim6",1.3f); juce::MemoryBlock b; v.getStateInformation(b); Voicer w; w.setStateInformation(b.getData(),int(b.getSize())); for(auto* p:v.getParameters()){ auto* id=dynamic_cast<juce::AudioProcessorParameterWithID*>(p); CHECK(getParam(v,id->paramID)==getParam(w,id->paramID)); } }
    juce::MemoryBlock b; if(!juce::File::getCurrentWorkingDirectory().getChildFile(baselineState).loadFileAsData(b)){ CHECK(false&&"baseline state file"); return; }
    Voicer v; setParam(v,"section",5); setParam(v,"indeplead",1); v.setStateInformation(b.getData(),int(b.getSize())); CHECK(getParam(v,"preset")==12); CHECK(getParam(v,"style")==2); CHECK(std::abs(getParam(v,"attacktrim3")-1.25f)<1e-5f); CHECK(std::abs(getParam(v,"min2")-.2f)<1e-5f); CHECK(getParam(v,"jazzattack")==1); CHECK(getParam(v,"section")==0); CHECK(getParam(v,"indeplead")==0); }
static void editor(){ where="editor"; Host h; h.set("section",6); h.set("indeplead",1); h.run(64,chord); std::unique_ptr<juce::AudioProcessorEditor> e(h.v.createEditor()); CHECK(e->getWidth()>=600); const auto d=h.v.describe(); std::cout<<d<<"\n"; CHECK(d.contains("SAATTB")&&d.contains("S1 ch7")&&d.contains("LEAD")&&d.contains("ESTIMATED")); }
#include "Tests035b.h"
#include "Tests036.h"
#include "Tests037.h"
#include "Tests038.h"
int main(int argc,char** argv){ juce::ScopedJuceInitialiser_GUI gui; configs(); sectionChange(); vibratoAge(); ccTest(); attack(); safety(); state(argc>1?argv[1]:"baseline.state"); editor(); blockIndependence(); t035b::all(argc>2?argv[2]:""); t036::all(); t037::all(); t038::all(); std::printf("Plugin: %d checks, %d failures\n",checks,failures); return failures!=0; }
