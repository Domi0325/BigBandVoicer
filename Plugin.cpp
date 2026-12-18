#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include "Arranger.h"
class Voicer final : public juce::AudioProcessor {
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
  return p;
 }
 Voicer():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)){}
 const juce::String getName() const override{return "Big Band Voicer";}
 bool acceptsMidi() const override{return true;} bool producesMidi() const override{return true;} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 0;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return {}; } void changeProgramName(int,const juce::String&) override{}
 bool hasEditor() const override{return true;} juce::AudioProcessorEditor* createEditor() override{return new juce::GenericAudioProcessorEditor(*this);}
 void prepareToPlay(double,int) override{held={}; active.fill(-1); velocity.fill(0); previousMode=-1; previousFlags=-1;}
 void releaseResources() override{}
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
  auto update=[&](int pos){
   std::array<int,16> desired; desired.fill(-1); std::array<int,16> notes{}; int n=0;
   for(int k=127;k>=0 && n<std::min(count,16-first);--k)if(held[k])notes[n++]=k;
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
   auto start=[&](int c){int v=velocity[desired[c]]; if(!v){for(int k=0;k<128;++k)if(held[k] && k%12==desired[c]%12){v=velocity[k];break;}} out.addEvent(juce::MidiMessage::noteOn(c+1,desired[c],(juce::uint8)(v?v:80)),pos);};
   // Same-channel note-on before old note-off permits monophonic legato.
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && active[c]>=0 && desired[c]>=0 && legato)start(c);
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && active[c]>=0)out.addEvent(juce::MidiMessage::noteOff(c+1,active[c]),pos);
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && desired[c]>=0 && !(legato && active[c]>=0))start(c);
   active=desired;
  };
  if(mode!=previousMode||count!=previousCount||first!=previousFirst||fill!=previousFill||flags!=previousFlags){update(0);previousMode=mode;previousCount=count;previousFirst=first;previousFill=fill;previousFlags=flags;}
  int pending=-1;
  for(const auto meta:midi){auto m=meta.getMessage();int pos=meta.samplePosition;if(pending>=0 && pos!=pending){update(pending);pending=-1;}
   if(m.isNoteOn()){held[m.getNoteNumber()]=true;velocity[m.getNoteNumber()]=m.getVelocity();pending=pos;}
   else if(m.isNoteOff()){held[m.getNoteNumber()]=false;pending=pos;}
   else if(m.isAllNotesOff()||m.isAllSoundOff()){held.fill(false);pending=pos;}
   else if(m.isController()||m.isPitchWheel()||m.isChannelPressure()){for(int c=first;c<std::min(16,first+count);++c){auto copy=m;copy.setChannel(c+1);out.addEvent(copy,pos);}}
  } if(pending>=0)update(pending); midi.swapWith(out);
 }
private:
 std::array<bool,128> held{}; std::array<int,128> velocity{}; std::array<int,16> active{}; juce::MidiBuffer out; int previousMode=-1,previousCount=-1,previousFirst=-1; bool previousFill=false; int previousFlags=-1;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Voicer();}
