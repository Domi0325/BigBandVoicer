#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <vector>
#include <algorithm>
class Voicer final : public juce::AudioProcessor {
public:
 juce::AudioProcessorValueTreeState params{*this,nullptr,"Settings",layout()};
 static juce::AudioProcessorValueTreeState::ParameterLayout layout(){
  juce::AudioProcessorValueTreeState::ParameterLayout p;
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode",1},"Voicing",juce::StringArray{"Close / as played","Drop 2","Drop 3","Drop 2 & 4"},0));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"voices",1},"Maximum voices",1,16,4));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"channel",1},"First output channel",1,16,1));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"fill",1},"Fill Voices",true));
  return p;
 }
 Voicer():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)){}
 const juce::String getName() const override{return "Big Band Voicer";}
 bool acceptsMidi() const override{return true;} bool producesMidi() const override{return true;} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 0;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return {}; } void changeProgramName(int,const juce::String&) override{}
 bool hasEditor() const override{return true;} juce::AudioProcessorEditor* createEditor() override{return new juce::GenericAudioProcessorEditor(*this);}
 void prepareToPlay(double,int) override{held={}; active.fill(-1); velocity.fill(0); previousMode=-1;}
 void releaseResources() override{}
 bool isBusesLayoutSupported(const BusesLayout& l) const override{return l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
 void getStateInformation(juce::MemoryBlock& b) override{if(auto x=params.copyState().createXml())copyXmlToBinary(*x,b);}
 void setStateInformation(const void* d,int n) override{if(auto x=getXmlFromBinary(d,n))if(x->hasTagName(params.state.getType()))params.replaceState(juce::ValueTree::fromXml(*x));}
 void processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi) override{
  audio.clear(); out.clear(); int mode=int(*params.getRawParameterValue("mode")), count=int(*params.getRawParameterValue("voices")), first=int(*params.getRawParameterValue("channel"))-1;
  bool fill=*params.getRawParameterValue("fill")>0.5f;
  auto update=[&](int pos){
   std::array<int,16> desired; desired.fill(-1); std::array<int,16> notes{}; int n=0;
   for(int k=127;k>=0 && n<std::min(count,16-first);--k)if(held[k])notes[n++]=k;
   // Preserve the melody and fill missing parts with octave doublings.
   const int original=n, target=std::min(count,16-first);
   if(fill && original>0){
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
   for(int i=0;i<n;++i)desired[first+i]=notes[i];
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && active[c]>=0)out.addEvent(juce::MidiMessage::noteOff(c+1,active[c]),pos);
   for(int c=0;c<16;++c)if(active[c]!=desired[c] && desired[c]>=0){int v=velocity[desired[c]]; if(!v && desired[c]+12<128)v=velocity[desired[c]+12]; out.addEvent(juce::MidiMessage::noteOn(c+1,desired[c],(juce::uint8)(v?v:80)),pos);} active=desired;
  };
  if(mode!=previousMode||count!=previousCount||first!=previousFirst||fill!=previousFill){update(0);previousMode=mode;previousCount=count;previousFirst=first;previousFill=fill;}
  int pending=-1;
  for(const auto meta:midi){auto m=meta.getMessage();int pos=meta.samplePosition;if(pending>=0 && pos!=pending){update(pending);pending=-1;}
   if(m.isNoteOn()){held[m.getNoteNumber()]=true;velocity[m.getNoteNumber()]=m.getVelocity();pending=pos;}
   else if(m.isNoteOff()){held[m.getNoteNumber()]=false;pending=pos;}
   else if(m.isAllNotesOff()||m.isAllSoundOff()){held.fill(false);pending=pos;}
   else if(m.isController()||m.isPitchWheel()||m.isChannelPressure()){for(int c=first;c<std::min(16,first+count);++c){auto copy=m;copy.setChannel(c+1);out.addEvent(copy,pos);}}
  } if(pending>=0)update(pending); midi.swapWith(out);
 }
private:
 std::array<bool,128> held{}; std::array<int,128> velocity{}; std::array<int,16> active{}; juce::MidiBuffer out; int previousMode=-1,previousCount=-1,previousFirst=-1; bool previousFill=false;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Voicer();}
