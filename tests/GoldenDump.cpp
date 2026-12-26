// Prints everything the plugin emits for deterministic random sessions that use
// only v0.3.4 parameters. Built once against v0.3.4 and once against the current
// source; tests/run_linux.sh requires the two dumps to be byte-identical.
#include "HostShim.h"
// Third argument "035a": also drive every v0.3.5a feature.
int main(int argc,char** argv){ const bool a35=argc>3&&std::string(argv[3])=="035a";
    juce::ScopedJuceInitialiser_GUI gui; const int seeds=argc>1?std::atoi(argv[1]):400;
    if(argc>2&&std::string(argv[2])!="-"){ Voicer v; if(a35){ setParam(v,"section",6); setParam(v,"indeplead",1); setParam(v,"leadoverlap",222); setParam(v,"sopranohigh",90); } setParam(v,"preset",12); setParam(v,"voices",4); setParam(v,"style",2); setParam(v,"attacktrim3",1.25f); setParam(v,"min2",.2f); setParam(v,"jazzattack",1); juce::MemoryBlock b; v.getStateInformation(b); juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]).replaceWithData(b.getData(),b.getSize()); }
    for(int seed=1;seed<=seeds;++seed){ std::mt19937 q(uint32_t(seed)*7919u); auto rnd=[&](int n){return int(q()%uint32_t(n));}; auto f=[&]{return float(q()%1000)/999.f;};
        Voicer v; const double sr=seed%2?44100:48000; v.prepareToPlay(sr,512); fakeNowMs=1000; sentCCs.clear();
        const bool plain=seed%3==0; // every third session: ordinary four-sax use
        auto randomise=[&](int k){ switch(k){ case 0:setParam(v,"mode",float(rnd(4)));break; case 1:if(!plain)setParam(v,"voices",float(1+rnd(16)));break; case 2:if(!plain)setParam(v,"channel",float(1+rnd(16)));break;
            case 3:setParam(v,"fill",float(rnd(2)));break; case 4:setParam(v,"smart",float(rnd(2)));break; case 5:setParam(v,"legato",float(rnd(2)));break; case 6:setParam(v,"range",float(rnd(2)));break; case 7:setParam(v,"lead",float(rnd(2)));break;
            case 8:setParam(v,"leader",float(1+rnd(6)));break; case 9:setParam(v,"style",float(rnd(4)));break; case 10:setParam(v,"overlap",150*f());break; case 11:setParam(v,"human",float(rnd(2)));break; case 12:setParam(v,"preset",float(rnd(23)));break; case 13:setParam(v,"amount",f());break;
            case 14:setParam(v,"organic",float(rnd(2)));break; case 15:setParam(v,"auto"+juce::String(rnd(6)),float(rnd(2)));break; case 16:setParam(v,"min"+juce::String(rnd(6)),f());break; case 17:setParam(v,"max"+juce::String(rnd(6)),f());break; case 18:setParam(v,"jazzattack",float(rnd(2)));break;
            case 19:setParam(v,"attackmix",f());break; case 20:setParam(v,"velprotect",float(rnd(2)));break; case 21:setParam(v,"attackon"+juce::String(rnd(4)),float(rnd(2)));break; case 22:setParam(v,"attacktrim"+juce::String(rnd(4)),.5f+f());break; case 23:setParam(v,"cctest",float(rnd(4)==0));break; case 24:setParam(v,"onset",600*f());break;
            case 25:case 26:setParam(v,"section",float(rnd(8)));break; case 27:setParam(v,"indepsustain",float(rnd(2)));break; case 28:setParam(v,"indeplead",float(rnd(2)));break; case 29:setParam(v,"leadoverlap",500*f());break; case 30:setParam(v,"settlems",rnd(2)*30*f());break; case 31:setParam(v,"retrigger",float(rnd(4)>0));break; case 32:setParam(v,"sopranolow",float(50+rnd(12)));break; case 33:setParam(v,"attackon"+juce::String(4+rnd(3)),float(rnd(2)));break; case 34:setParam(v,"attacktrim"+juce::String(4+rnd(3)),.5f+f());break; case 35:setParam(v,"cctarget",float(rnd(43)));break; } };
        const int kinds=a35?36:25;
        for(int i=0;i<kinds;++i) if(rnd(2)) randomise(i);
        std::set<int> held; int64_t t=0;
        for(int b=0;b<120;++b){ if(rnd(12)==0) randomise(rnd(kinds)); const int n=1+rnd(1024); std::vector<Ev> in; int pos=0;
            for(int k=rnd(6);k>0;--k){ pos=std::min(n-1,pos+(rnd(2)?0:rnd(300))); juce::MidiMessage m; const int ch=1+(rnd(8)?0:rnd(16));
                if(rnd(12)==0) m=juce::MidiMessage::controllerEvent(ch,1+rnd(100),rnd(128)); else if(rnd(20)==0) m=juce::MidiMessage::pitchWheel(ch,rnd(16384)); else if(rnd(25)==0) m=juce::MidiMessage::channelPressureChange(ch,rnd(128)); else if(rnd(60)==0){ m=juce::MidiMessage::allNotesOff(ch); held.clear(); }
                else if(!held.empty()&&rnd(2)){ auto it=held.begin(); std::advance(it,rnd(int(held.size()))); m=rnd(3)?juce::MidiMessage::noteOff(ch,*it):juce::MidiMessage::noteOn(ch,*it,juce::uint8(0)); held.erase(it); }
                else { const int k2=36+rnd(56); m=juce::MidiMessage::noteOn(ch,k2,juce::uint8(1+rnd(127))); held.insert(k2); }
                in.push_back({t+pos,m}); }
            for(auto& e:runBlock(v,t,n,in)){ std::cout<<seed<<' '<<e.t; for(int i=0;i<e.m.getRawDataSize();++i) std::cout<<' '<<int(e.m.getRawData()[i]); std::cout<<'\n'; }
            t+=n; for(int k=0;k<2;++k){ fakeNowMs+=1000.0*n/sr/2; v.timerCallback(); } for(auto& c:sentCCs) std::cout<<seed<<" cc "<<c.channel<<' '<<c.cc<<' '<<c.value<<'\n'; sentCCs.clear(); }
    }
}
