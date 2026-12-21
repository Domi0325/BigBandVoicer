#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include "Arranger.h"
#include "Performance.h"
#include "Organic.h"
#include "JazzAttack.h"
#include <atomic>
class Voicer final : public juce::AudioProcessor, private juce::Timer {
public:
 juce::AudioProcessorValueTreeState params{*this,nullptr,"Settings",layout()};
 static juce::AudioProcessorValueTreeState::ParameterLayout layout(){
  juce::AudioProcessorValueTreeState::ParameterLayout p;
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode",1},"Voicing",juce::StringArray{"Close / as played","Drop 2","Drop 3","Drop 2 & 4"},0));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"voices",1},"Maximum voices",1,16,4));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"channel",1},"First output channel",1,16,1));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"fill",1},"Fill Voices",true));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"smart",1},"Smart Voice Leading",true));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"legato",1},"Legato Mode",true));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"range",1},"Sax Range Protection",true));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"lead",1},"Lead Instrument Mode",false));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"leader",1},"Lead voice (1-16)",1,16,1));
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"style",1},"Arrangement",juce::StringArray{"Manual / legacy","Classic sax","Soul / Motown","Open gospel"},1));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"overlap",1},"Lead overlap ms",0.f,150.f,50.f));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"human",1},"Pitch humanizer (opt in)",false));
  juce::StringArray names; for(auto& preset:Performance::presets)names.add(preset.name);
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"preset",1},"Performance preset",names,9));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"amount",1},"Humanize amount",0.f,1.f,.65f));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"cents",1},"Intonation multiplier",0.f,2.f,1.f));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"depth",1},"Vibrato multiplier",0.f,2.f,1.f));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"onset",1},"Vibrato onset ms",0.f,600.f,250.f));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"bendrange",1},"Receiver bend range semitones",1.f,12.f,2.f));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"cctest",1},"CC20 TEST to bigband (3 sec sweep)",false));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"organic",1},"Organic CC automation",false));
  const char* labels[]={"Vibrato depth","Vibrato rate","Dynamic pitch","Breath noise","Growl","Key noise"};
  for(int k=0;k<6;++k){auto id=juce::String(k);auto name=juce::String(labels[k]);
   p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"auto"+id,1},name+" auto",k==0||k==1));
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"min"+id,1},name+" minimum",0.f,1.f,0.f));
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"max"+id,1},name+" maximum",0.f,1.f,1.f));
  }
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"jazzattack",1},"Jazz adaptive attack (Vel. Hard)",false));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"attackmix",1},"Adaptive attack strength",0.f,1.f,.7f));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"velprotect",1},"Soft-context velocity outlier protection",true));
  const char* playerNames[]={"Alto","Tenor 1","Tenor 2","Baritone"};
  for(int i=0;i<4;++i){
   auto id=juce::String(i); auto name=juce::String(playerNames[i]);
   p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"attackon"+id,1},name+" adaptive attack",true));
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"attacktrim"+id,1},name+" attack time multiplier",.5f,1.5f,1.f));
  }
  return p;
 }
 Voicer():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)){for(auto& n: sounding)n.store(-1);startTimerHz(60);}
 ~Voicer() override {stopTimer(); midiDevice.reset();}
 const juce::String getName() const override{return "Big Band Voicer";}
 bool acceptsMidi() const override{return true;} bool producesMidi() const override{return true;} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 0;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return {}; } void changeProgramName(int,const juce::String&) override{}
 bool hasEditor() const override{return true;} juce::AudioProcessorEditor* createEditor() override{return new juce::GenericAudioProcessorEditor(*this);}
 void prepareToPlay(double sr,int) override{sampleRate=sr; clock=0; deadline=-1; latest=-1; perf=Performance{}; attackRng=Performance{}; velocityContext.reset(); wasHuman=false;held={}; active.fill(-1); velocity.fill(0); previousMode=-1; previousFlags=-1;}
 void releaseResources() override{for(auto& n:sounding)n.store(-1); }
 bool isBusesLayoutSupported(const BusesLayout& l) const override{return l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
 void getStateInformation(juce::MemoryBlock& b) override{if(auto x=params.copyState().createXml())copyXmlToBinary(*x,b);}
 void setStateInformation(const void* d,int n) override{if(auto x=getXmlFromBinary(d,n))if(x->hasTagName(params.state.getType()))params.replaceState(juce::ValueTree::fromXml(*x));}
 void processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi) override{
  audio.clear(); out.clear(); int mode=int(*params.getRawParameterValue("mode")), count=int(*params.getRawParameterValue("voices")), first=int(*params.getRawParameterValue("channel"))-1;
  bool fill=*params.getRawParameterValue("fill")>0.5f;
  bool smart=*params.getRawParameterValue("smart")>0.5f, legato=*params.getRawParameterValue("legato")>0.5f, range=*params.getRawParameterValue("range")>0.5f, lead=*params.getRawParameterValue("lead")>0.5f;
  int leader=std::min(std::min(count,16-first)-1,int(*params.getRawParameterValue("leader"))-1);
  int style=int(*params.getRawParameterValue("style"));
  int flags=512*style+int(smart)+2*int(legato)+4*int(range)+8*int(lead)+16*leader;
  auto val=[&](const char* id){return params.getRawParameterValue(id)->load();};
  bool human=val("human")>.5f && val("organic")<=.5f; auto preset=Performance::presets[int(val("preset"))];
  int block=audio.getNumSamples();
  const float attackMix=val("attackmix");
  bbv::JazzProfile activeJazzProfile{};
  const bool adaptive=val("jazzattack")>.5f && count==4 && attackMix>0.f && bbv::jazzProfile(int(val("preset")),activeJazzProfile);
  const bool protectVelocity=val("velprotect")>.5f;
  std::array<bool,4> attackOn{};
  std::array<float,4> attackTrim{};
  for(int i=0;i<4;++i){
   auto id=juce::String(i);
   attackOn[i]=params.getRawParameterValue("attackon"+id)->load()>.5f;
   attackTrim[i]=params.getRawParameterValue("attacktrim"+id)->load();
  }
  if(!adaptive)velocityContext.reset();
  int batchSum=0,batchCount=0;
  auto finishBatch=[&](int pos){
   if(adaptive && batchCount>0)velocityContext.observe(batchSum/batchCount,clock+pos);
   batchSum=0;batchCount=0;
  };
  auto update=[&](int pos){
   std::array<int,16> desired; desired.fill(-1); std::array<int,16> notes{}; int n=0;
   for(int k=127;k>=0 && n<std::min(count,16-first);--k)if(held[k])notes[n++]=k;
   if(lead && n==2 && deadline>=0 && clock+pos<deadline){notes[0]=(latest>=0 && held[latest])?latest:notes[0];n=1;}
   // Preserve the melody and fill missing parts with octave doublings.
   const int original=n, target=std::min(count,16-first);
   if(fill && original>0 && !(lead && original==1)){
    for(int octave=1; octave<=10 && n<target; ++octave){
     for(int i=0;i<original && n<target;++i){
      int candidate=notes[i]-12*octave;
      if(candidate>=0 && std::find(notes.begin(),notes.begin()+n,candidate)==notes.begin()+n)notes[n++]=candidate;
     }
    }
    for(int octave=1; octave<=10 && n<target; ++octave){
     for(int i=0;i<original && n<target;++i){
      int candidate=notes[i]+12*octave;
      if(candidate<=127 && std::find(notes.begin(),notes.begin()+n,candidate)==notes.begin()+n)notes[n++]=candidate;
     }
    }
    // Extreme MIDI ranges may exhaust distinct octave placements.
    while(n<target){notes[n]=notes[n%original];++n;}
    std::sort(notes.begin(),notes.begin()+n,std::greater<int>());
   }
   auto drop=[&](int i){if(i<n && notes[i]>=12)notes[i]-=12;};
   if(mode==1)drop(1); if(mode==2)drop(2); if(mode==3){drop(1);drop(3);} std::sort(notes.begin(),notes.begin()+n,std::greater<int>());
   // Concert-pitch conservative sax ranges, applied only to the four-part setup.
   auto fit=[&](int note,int voice){
    if(!range || count!=4)return note;
    constexpr int lo[4]={49,44,44,36}, hi[4]={80,75,75,67};
    while(note>hi[voice])note-=12;
    while(note<lo[voice])note+=12;
    return note;
   };
   if(lead && original==1)desired[first+leader]=fit(notes[0],leader);
   else {
    for(int i=0;i<n;++i)desired[first+i]=fit(notes[i],i);
    // Search all assignments for small sections. Keep exact common tones first,
    // then minimise movement, with a penalty for departing from ranked voicing.
    if(style>0 && count==4 && n==4){
     std::array<int,4> seed{}, old{}; for(int i=0;i<4;++i){seed[i]=notes[i];old[i]=active[first+i];}
     auto arranged=arrangeSax(seed,old,style,range,smart); for(int i=0;i<4;++i)desired[first+i]=arranged[i];
    } else if(smart && n>1 && n<=6 && style==0){
     std::array<int,16> order{}; for(int i=0;i<n;++i)order[i]=i;
     int best=1000000;
     do {
      int cost=0; std::array<int,16> candidate; candidate.fill(-1);
      for(int i=0;i<n;++i){int c=first+i, p=fit(notes[order[i]],i); candidate[c]=p;
       cost+=3*std::abs(i-order[i]);
       if(active[c]>=0 && active[c]!=p)cost+=100+std::abs(active[c]-p);
       if(i>0 && candidate[c-1]<p)cost+=12;
      }
      if(cost<best){best=cost;desired=candidate;}
     }while(std::next_permutation(order.begin(),order.begin()+n));
    }
   }
   auto start=[&](int c){
    if(human)perf.start(c,preset.rate);
    const int player=c-first;
    const bool adaptivePlayer=adaptive && player>=0 && player<4 && attackOn[player];
    int v=velocity[desired[c]];
    if(!v || (adaptivePlayer && !held[desired[c]])){
     v=0;for(int k=0;k<128;++k)if(held[k] && k%12==desired[c]%12){v=velocity[k];break;}
    }
    if(!v)v=80;
    if(adaptivePlayer){
     const bool solo=std::count_if(desired.begin(),desired.end(),[](int x){return x>=0;})==1;
     v=bbv::adaptiveVelocity(v,int(val("preset")),player,solo,attackMix,attackTrim[player],
                             protectVelocity,velocityContext,attackRng.random()*val("amount"));
    }
    out.addEvent(juce::MidiMessage::noteOn(c+1,desired[c],(juce::uint8)v),pos);
   };
   // Same-channel note-on before old note-off permits monophonic legato.
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && active[c]>=0 && desired[c]>=0 && legato)start(c);
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && active[c]>=0)out.addEvent(juce::MidiMessage::noteOff(c+1,active[c]),pos);
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && desired[c]>=0 && !(legato && active[c]>=0))start(c);
   active=desired;
  };
  if(mode!=previousMode||count!=previousCount||first!=previousFirst||fill!=previousFill||flags!=previousFlags){update(0);previousMode=mode;previousCount=count;previousFirst=first;previousFill=fill;previousFlags=flags;}
  auto advance=[&](int pos){if(deadline>=0 && deadline<clock+block && deadline<=clock+pos){int at=int(std::max<int64_t>(0,deadline-clock));deadline=-1;update(at);}};
  int pending=-1;
  for(const auto meta:midi){auto m=meta.getMessage();int pos=meta.samplePosition;if(pending>=0 && pos!=pending){velocityContext.expire(clock+pending,sampleRate);update(pending);finishBatch(pending);pending=-1;} advance(pos);
   if(m.isNoteOn()){latest=m.getNoteNumber();held[m.getNoteNumber()]=true; if(lead && std::count(held.begin(),held.end(),true)==2)deadline=clock+pos+int64_t(sampleRate*val("overlap")/1000);velocity[m.getNoteNumber()]=m.getVelocity();if(adaptive){batchSum+=m.getVelocity();++batchCount;}pending=pos;}
   else if(m.isNoteOff()){held[m.getNoteNumber()]=false;if(std::count(held.begin(),held.end(),true)<2)deadline=-1;pending=pos;}
   else if(m.isAllNotesOff()||m.isAllSoundOff()){held.fill(false);deadline=-1;velocityContext.reset();batchSum=0;batchCount=0;pending=pos;}
   else if(m.isController()||m.isPitchWheel()||m.isChannelPressure()){for(int c=first;c<std::min(16,first+count);++c){auto copy=m;copy.setChannel(c+1);out.addEvent(copy,pos);}}
  } if(pending>=0){velocityContext.expire(clock+pending,sampleRate);update(pending);finishBatch(pending);} if(block>0)advance(block-1);
  if(block>0){for(int c=0;c<16;++c){if(human && active[c]>=0){float pitch=perf.tick(c,float(block/sampleRate),preset.cents*val("cents"),preset.depth*val("depth"),val("onset")/1000,val("amount"));out.addEvent(juce::MidiMessage::pitchWheel(c+1,Performance::bend(pitch,val("bendrange"))),block-1);}else if(wasHuman)out.addEvent(juce::MidiMessage::pitchWheel(c+1,8192),block-1);}} wasHuman=human;
  for(int i=0;i<4;++i)sounding[i].store(first+i<16?active[first+i]:-1);
  clock+=block;midi.swapWith(out);
 }
private:
 // Message-thread-only device access: no OS MIDI calls in processBlock.
 std::unique_ptr<juce::MidiOutput> midiDevice;
 double testStart=0, nextRetry=0;
 int lastSent=-1;
 Organic organic; std::array<std::atomic<int>,4> sounding; std::array<int,24> lastCC{}; double lastTick=0; bool wasTest=false;
 void timerCallback() override {
  const double now=juce::Time::getMillisecondCounterHiRes();
  bool test=params.getRawParameterValue("cctest")->load()>.5f;
  bool automatic=params.getRawParameterValue("organic")->load()>.5f;
  if(!test && !automatic){
   midiDevice.reset(); lastSent=-1; nextRetry=0; lastCC.fill(-1); lastTick=0; wasTest=false; return;
  }
  if(!midiDevice){
   if(now<nextRetry)return;
   nextRetry=now+1000;
   for(const auto& device:juce::MidiOutput::getAvailableDevices()){
    if(device.name.equalsIgnoreCase("bigband")){
     midiDevice=juce::MidiOutput::openDevice(device.identifier); break;
    }
   }
   if(!midiDevice)return;
   testStart=now; lastSent=-1; lastCC.fill(-1);
  }
  if(!test){
   if(wasTest)lastCC.fill(-1);wasTest=false;
   float dt=lastTick>0?float(std::clamp((now-lastTick)/1000.0,0.0,.1)):.016f;lastTick=now;
   auto val=[&](const juce::String& id){return params.getRawParameterValue(id)->load();};
   for(int i=0;i<4;++i){auto values=organic.tick(i,sounding[i].load(),dt,int(val("preset")),val("amount"),val("onset")/1000.f);
    for(int k=0;k<6;++k){auto id=juce::String(k);int j=k*4+i;if(val("auto"+id)<.5f){lastCC[j]=-1;continue;}
     float lo=val("min"+id),hi=val("max"+id);if(lo>hi)std::swap(lo,hi);
     int v=int(127.f*(lo+(hi-lo)*values[k])+.5f);
     if(v!=lastCC[j]){midiDevice->sendMessageNow(juce::MidiMessage::controllerEvent(1,20+j,v));lastCC[j]=v;}
    }
   }return;
  }
  if(!wasTest){testStart=now;lastSent=-1;}wasTest=true;
  const double phase=std::fmod((now-testStart)/3000.0,1.0);
  const int value=int(127.0*(1.0-std::abs(2.0*phase-1.0))+.5);
  if(value!=lastSent){
   midiDevice->sendMessageNow(juce::MidiMessage::controllerEvent(1,20,value));
   lastSent=value;
  }
 }

 bbv::VelocityContext velocityContext; Performance attackRng;
 Performance perf; double sampleRate=44100; int64_t clock=0,deadline=-1; int latest=-1; bool wasHuman=false;
 std::array<bool,128> held{}; std::array<int,128> velocity{}; std::array<int,16> active{}; juce::MidiBuffer out; int previousMode=-1,previousCount=-1,previousFirst=-1; bool previousFill=false; int previousFlags=-1;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Voicer();}
