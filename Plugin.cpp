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
#include "SectionRouting.h"
#include "VoiceEngine.h"
#include "Dynamics.h"
#include "OrganicMotor.h"
#include <atomic>
#include <cstring>
#include <string>
#ifndef BBV_VERSION
#define BBV_VERSION "dev"
#endif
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
  // v0.3.5a. Appended only; every default reproduces v0.3.4.
  juce::StringArray sectionNames; for(auto& s:bbv::sections)sectionNames.add(s.name);
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"section",1},"Sax section",sectionNames,0));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"indepsustain",1},"Independent voice sustain",false));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"indeplead",1},"Independent lead (highest held note)",false));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"leadoverlap",1},"Independent lead overlap tolerance ms",0.f,500.f,60.f));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"settlems",1},"Chord settle ms (adds latency to chords)",0.f,30.f,0.f));
  p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"retrigger",1},"Repeated note re-attacks",true));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"sopranolow",1},"Soprano range low (ESTIMATE)",36,84,bbv::sopranoEstimate.lo));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"sopranohigh",1},"Soprano range high (ESTIMATE)",60,100,bbv::sopranoEstimate.hi));
  for(int i=4;i<bbv::kPlayers;++i){
   auto id=juce::String(i); auto name=juce::String(bbv::playerProfiles[size_t(i)].name);
   p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"attackon"+id,1},name+" adaptive attack",true));
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"attacktrim"+id,1},name+" attack time multiplier",.5f,1.5f,1.f));
  }
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"cctarget",1},"CC TEST target",ccTargets(),0));
  // v0.3.5b. A bypass overrides a module without touching its settings.
  auto flag=[&](const char* id,const char* name){p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id,1},name,false));};
  flag("bypassfull","FULL MIDI BYPASS (input unchanged)");
  flag("bypassperf","PERFORMANCE BYPASS (voicing stays)");
  flag("bypvoicing","Bypass: fill, drop and arrangement");
  flag("byplead","Bypass: independent lead");
  flag("bypsustain","Bypass: independent sustain");
  flag("bypattack","Bypass: adaptive attack");
  flag("byporganic","Bypass: organic CC");
  flag("byphuman","Bypass: pitch humanizer");
  // v0.3.6 lead / ensemble dynamics
  flag("dynon","Lead / Ensemble dynamics");
  for(int g=0;g<2;++g){
   const juce::String id=g?"ens":"lead", name=g?"Ensemble ":"Lead ";
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"int",1},name+"dynamics intensity",0.f,1.f,1.f));
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"scale",1},name+"velocity scaling",0.f,2.f,1.f));
   p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id+"vmin",1},name+"velocity minimum",1,127,1));
   p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id+"vmax",1},name+"velocity maximum",1,127,127));
   p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"attack",1},name+"attack time multiplier",.25f,4.f,1.f));
  }
  flag("bypdyn","Bypass: lead / ensemble dynamics");
  // v0.3.7 lead instrument, melody rule, chord detection, harmony position
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"leadinst",1},"Lead instrument",juce::StringArray{"By Lead voice number","Soprano 1","Alto 1","Alto 2","Alto 3","Tenor 1","Tenor 2","Baritone 1"},0));
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"melody",1},"Melody note",juce::StringArray{"Highest note","Lowest note","Intelligent (heuristic)","Keyboard split","Separate MIDI channel","Pianist (top voice lock)"},0));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"splitnote",1},"Keyboard split note",0,127,72,juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v,int){return juce::MidiMessage::getMidiNoteName(v,true,true,5);}).withValueFromStringFunction(noteFromText)));
  flag("splitbelow","Lead plays below the split");
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"leadchannel",1},"Lead MIDI input channel",1,16,2));
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"harmonypos",1},"Harmony position",juce::StringArray{"Auto","Above lead","Below lead","Around lead"},0));
  flag("detect","Intelligent chord detection");
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"legatotol",1},"Legato overlap tolerance ms",0.f,1000.f,300.f));
  p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"chordwin",1},"Chord detection window ms",0.f,150.f,50.f));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"minchord",1},"Minimum notes for chord",2,6,2));
  flag("bypdetect","Bypass: chord detection");
  // v0.3.8 Organic Performance Engine 2.0. Min, max and auto switches are shared
  // with the legacy engine; all defaults below are provisional.
  auto number=[&](const juce::String& id,const juce::String& name,float lo,float hi,float def){p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,1},name,lo,hi,def));};
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"orgmode",1},"Organic engine",juce::StringArray{"Legacy (v0.3.5a)","Organic 2.0"},0));
  constexpr float speed[]={.3f,.15f,.2f,.12f,.3f,.3f},smooth[]={250,800,500,900,120,150},intensity[]={.5f,.4f,.4f,.35f,.4f,.4f},expression[]={.6f,.2f,.4f,-.2f,.7f,.2f};
  for(int k=0;k<6;++k){const juce::String id(k),name(labels[k]);
   number("speed"+id,name+" variation speed",0.f,1.f,speed[k]); number("smooth"+id,name+" smoothing ms",0.f,3000.f,smooth[k]);
   number("inten"+id,name+" intensity",0.f,1.f,intensity[k]); number("expr"+id,name+" expression dependency",-1.f,1.f,expression[k]);}
  number("viblow","Vibrato depth at lowest expression",0.f,1.f,.15f); number("vibhigh","Vibrato depth at highest expression",0.f,1.f,.8f); number("vibcurve","Vibrato expression curve",.3f,3.f,1.f);
  number("orgcouple","Players move together",0.f,1.f,.3f);
  p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"exprsource",1},"Expression input",juce::StringArray{"Auto (CC11 or CC2)","CC1","CC2","CC7","CC11","Channel pressure"},0));
  number("exprfixed","Expression when no input arrives",0.f,1.f,.6f);
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"orgseed",1},"Random seed (0 = new every time)",0,9999,0));
  return p;
 }
 static int noteFromText(const juce::String& t){
  for(int k=0;k<128;++k)if(juce::MidiMessage::getMidiNoteName(k,true,true,5).equalsIgnoreCase(t.trim()))return k;
  return std::clamp(t.getIntValue(),0,127);
 }
 // Entry n is CC20+n; the last entry walks through all 42, 3 s each.
 static juce::StringArray ccTargets(){
  juce::StringArray a; for(int cc=20;cc<20+bbv::kCcCount;++cc)for(int k=0;k<bbv::kCcGroups;++k)for(int i=0;i<bbv::kPlayers;++i)
   if(bbv::ccFor(i,k)==cc)a.add("CC"+juce::String(cc)+" "+bbv::playerProfiles[size_t(i)].name+" "+juce::String(bbv::ccGroupName[size_t(k)]).toLowerCase());
  a.add("All 42 in turn"); return a;
 }
 // Not part of an A/B snapshot: diagnostics and the master bypass.
 static bool snapshotted(const std::string& id){return id!="cctest"&&id!="cctarget"&&id!="bypassfull";}
 Voicer():AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)){
  for(auto& n: sounding)n.store(0);
  for(auto* x:getParameters())if(auto* q=dynamic_cast<juce::RangedAudioParameter*>(x))table.push_back({q->paramID.toStdString(),params.getRawParameterValue(q->paramID),q});
  std::sort(table.begin(),table.end(),[](const Entry& a,const Entry& b){return a.id<b.id;});
  live.resize(table.size()); staging.resize(table.size()); refresh();
  for(int i=0;i<bbv::kPlayers;++i){attackOnAt[size_t(i)]=indexOf(("attackon"+std::to_string(i)).c_str());attackTrimAt[size_t(i)]=indexOf(("attacktrim"+std::to_string(i)).c_str());}
  for(auto& x:exprSeen)x.store(-1); for(auto& x:strikeVelocity)x.store(80);
  active.fill(-1); lastCC.fill(-1); startTimerHz(60);
 }
 ~Voicer() override {stopTimer(); midiDevice.reset();}
 const juce::String getName() const override{return "Big Band Voicer";}
 bool acceptsMidi() const override{return true;} bool producesMidi() const override{return true;} bool isMidiEffect() const override{return false;}
 double getTailLengthSeconds() const override{return 0;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const juce::String getProgramName(int) override{return {}; } void changeProgramName(int,const juce::String&) override{}
 bool hasEditor() const override{return true;} juce::AudioProcessorEditor* createEditor() override;
 void prepareToPlay(double sr,int) override{
  // Notes that still sound are ended in the next block instead of being forgotten.
  refresh(); queueFlush(); engine.reset(engineSettings()); inputMask.fill(0); wasEngine=false; resetRequested.store(false); out.ensureSize(8192);
  sampleRate=sr; clock=0; deadline=-1; latest=-1; perf=Performance{}; attackRng=Performance{}; velocityContext.reset(); wasHuman=false;held={}; active.fill(-1); velocity.fill(0); previousMode=-1; previousFlags=-1;}
 void releaseResources() override{for(auto& n:sounding)n.store(0); }
 void reset() override{resetRequested.store(true);}
 bool isBusesLayoutSupported(const BusesLayout& l) const override{return l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
 void getStateInformation(juce::MemoryBlock& b) override{
  if(auto x=params.copyState().createXml()){x->setAttribute("stateVersion",BBV_VERSION);x->addChildElement(snapshotsToXml().release());copyXmlToBinary(*x,b);}}
 void setStateInformation(const void* d,int n) override{if(auto x=getXmlFromBinary(d,n))restore(*x);}
 // Settings as text, to carry them between differently named builds.
 juce::String settingsAsText(){auto x=params.copyState().createXml();x->setAttribute("stateVersion",BBV_VERSION);x->addChildElement(snapshotsToXml().release());return x->toString();}
 bool settingsFromText(const juce::String& t){auto x=juce::parseXML(t);if(!x||!x->hasTagName(params.state.getType()))return false;restore(*x);return true;}

 // Writes a starting point into the visible dynamics parameters.
 void loadDynamicsProfile(int index){
  const auto& x=bbv::dynamicsProfiles[size_t(index)]; const juce::String id=x.ensemble?"ens":"lead";
  auto set=[&](const juce::String& i,float v){auto* q=params.getParameter(i);q->setValueNotifyingHost(q->convertTo0to1(v));};
  SwitchGuard g(*this);
  set(id+"int",x.d.intensity);set(id+"scale",x.d.scale);set(id+"vmin",float(x.d.min));set(id+"vmax",float(x.d.max));set(id+"attack",x.d.attack);set("dynon",1.f);
 }
 // ---- A/B: complete parameter snapshots. The slot in use is the live state.
 int currentSlot() const {return slotNow.load();}
 void selectSlot(int wanted){
  const juce::ScopedLock l(snapLock); const int now=slotNow.load(); if(wanted==now)return;
  snap[size_t(now)]=capture(); if(snap[size_t(wanted)].empty())snap[size_t(wanted)]=snap[size_t(now)];
  slotNow.store(wanted); applySnapshot(snap[size_t(wanted)]);
 }
 void copySlot(int from,int to){
  const juce::ScopedLock l(snapLock); const int now=slotNow.load(); if(from==to)return;
  if(from==now)snap[size_t(from)]=capture();
  if(snap[size_t(from)].empty())return; // never used, nothing to copy
  snap[size_t(to)]=snap[size_t(from)]; if(to==now)applySnapshot(snap[size_t(to)]);
 }
 void processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi) override{
  audio.clear(); out.clear(); refresh();
  if(raw("bypassfull")>.5f){passThrough(audio,midi,true);return;}
  bypassed.store(false);
  if(wasBypassed)leaveBypass();
  perfOff=raw("bypassperf")>.5f; attackOff=perfOff||raw("bypattack")>.5f; humanOff=perfOff||raw("byphuman")>.5f; voicingOff=raw("bypvoicing")>.5f;
  readDynamics();
  const auto wanted=engineSettings();
  const bool useEngine=wanted.section!=0||wanted.sustain||wanted.lead;
  const bool stopped=resetRequested.exchange(false);
  if(stopped && wasEngine){queueFlush();engine.reset(wanted);inputMask.fill(0);held.fill(false);}
  emitFlush();
  if(!useEngine && wasEngine)engineToLegacy(); // before this block's input is tracked
  trackInput(midi,useEngine);
  if(useEngine)processSection(audio,midi,wanted); else processLegacy(audio,midi);
  wasEngine=useEngine;
 }
 // Host bypass ends our notes and passes the input on; keys that are already
 // down stay silent until struck again. The plugin's own Full MIDI Bypass hands
 // held keys over in both directions, so it can be compared on a held chord.
 void processBlockBypassed(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi) override{audio.clear();out.clear();refresh();passThrough(audio,midi,false);}
private:
 void passThrough(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi,bool handOver){
  if(!wasBypassed){
   if(handOver)for(int k=0;k<128;++k){passMask[size_t(k)]=wasEngine?engine.inputMask(k):inputMask[size_t(k)];if(passMask[size_t(k)]&&wasEngine)velocity[size_t(k)]=engine.keyVelocity(k);}
   queueFlush();engine.reset(engineSettings());held.fill(false);inputMask.fill(0);deadline=-1;wasEngine=false;
   emitFlush();
   if(wasHuman){for(int c=0;c<16;++c)out.addEvent(juce::MidiMessage::pitchWheel(c+1,8192),0);wasHuman=false;}
   if(handOver)for(int k=0;k<128;++k)for(int c=0;c<16;++c)if(passMask[size_t(k)]>>c&1)out.addEvent(juce::MidiMessage::noteOn(c+1,k,juce::uint8(std::clamp(velocity[size_t(k)],1,127))),0);
   wasBypassed=true;
  }
  adoptAfterBypass=handOver; bypassed.store(true); emitFlush();
  for(const auto meta:midi){const auto m=meta.getMessage();
   if(m.isNoteOnOrOff()){auto& mask=passMask[size_t(m.getNoteNumber())];const uint16_t bit=uint16_t(1u<<(m.getChannel()-1));if(m.isNoteOn()){mask|=bit;velocity[size_t(m.getNoteNumber())]=m.getVelocity();}else mask&=uint16_t(~bit);}
   else if(m.isAllNotesOff()||m.isAllSoundOff())for(auto& mask:passMask)mask&=uint16_t(~(1u<<(m.getChannel()-1)));
   else observeController(m);
   out.addEvent(m,meta.samplePosition);}
  for(auto& n:sounding)n.store(0);
  clock+=audio.getNumSamples(); midi.swapWith(out);
 }
 void leaveBypass(){
  wasBypassed=false; inputMask.fill(0); held.fill(false); active.fill(-1); latest=-1; deadline=-1; previousMode=-1;
  for(int k=0;k<128;++k){flushMask[size_t(k)]|=passMask[size_t(k)];if(adoptAfterBypass){inputMask[size_t(k)]=passMask[size_t(k)];held[size_t(k)]=passMask[size_t(k)]!=0;}passMask[size_t(k)]=0;}
  emitFlush();
  // Controllers went to one channel only while bypassed: bring all players level.
  const auto s=engineSettings(); unsigned now=0;
  if(s.section!=0||s.sustain||s.lead)now=bbv::sectionMask(s.section); else {const int first=int(raw("channel"))-1;for(int c=first;c<std::min(16,first+int(raw("voices")));++c)now|=1u<<c;}
  for(int c=0;c<16;++c)if(now>>c&1u)joinPlayer(c,0);
  legacyMask=now;
 }
 // ---- parameter access for the audio thread: one coherent copy per block.
 // While a snapshot or a stored state is being applied the previous copy stays
 // in use, so no half-switched mixture is ever played.
 struct Entry{std::string id;std::atomic<float>* source;juce::RangedAudioParameter* param;};
 std::vector<Entry> table; std::vector<float> live,staging; std::atomic<int> switching{0}; std::atomic<uint32_t> switches{0};
 struct SwitchGuard{Voicer& v;explicit SwitchGuard(Voicer& x):v(x){++v.switching;}~SwitchGuard(){++v.switches;--v.switching;}};
 int indexOf(const char* id) const {
  int a=0,b=int(table.size())-1; while(a<=b){const int m=(a+b)/2,c=std::strcmp(id,table[size_t(m)].id.c_str());if(!c)return m;if(c<0)b=m-1;else a=m+1;}
  jassertfalse; return 0;
 }
 float raw(const char* id) const {return live[size_t(indexOf(id))];}
 float now(const juce::String& id) const {return params.getRawParameterValue(id)->load();} // message thread
 void refresh(){
  const auto before=switches.load(); if(switching.load())return;
  for(size_t i=0;i<table.size();++i)staging[i]=table[i].source->load();
  if(!switching.load() && switches.load()==before)live.swap(staging);
 }
 using Snapshot=std::vector<float>; // real values, in table order
 std::array<Snapshot,2> snap; std::atomic<int> slotNow{0}; juce::CriticalSection snapLock;
 Snapshot capture() const {Snapshot x;for(auto& e:table)x.push_back(e.source->load());return x;}
 void applySnapshot(const Snapshot& x){
  SwitchGuard g(*this);
  for(size_t i=0;i<table.size();++i)if(snapshotted(table[i].id) && table[i].source->load()!=x[i])table[i].param->setValueNotifyingHost(table[i].param->convertTo0to1(x[i]));
 }
 std::unique_ptr<juce::XmlElement> snapshotsToXml(){
  const juce::ScopedLock l(snapLock); const int now=slotNow.load(); if(!snap[0].empty()||!snap[1].empty())snap[size_t(now)]=capture();
  auto x=std::make_unique<juce::XmlElement>("AB"); x->setAttribute("slot",now);
  for(int k=0;k<2;++k)if(!snap[size_t(k)].empty()){auto* c=x->createNewChildElement(k?"B":"A");for(size_t i=0;i<table.size();++i)if(snapshotted(table[i].id))c->setAttribute(juce::String(table[i].id),double(snap[size_t(k)][i]));}
  return x;
 }
 void restore(juce::XmlElement& x){
  const juce::ScopedLock l(snapLock); snap={}; slotNow.store(0);
  if(auto* ab=x.getChildByName("AB")){
   for(int k=0;k<2;++k)if(auto* c=ab->getChildByName(k?"B":"A")){Snapshot v;for(auto& e:table)v.push_back(float(c->getDoubleAttribute(juce::String(e.id),double(e.param->convertFrom0to1(e.param->getDefaultValue())))));snap[size_t(k)]=v;}
   slotNow.store(std::clamp(ab->getIntAttribute("slot"),0,1)); x.removeChildElement(ab,true);
  }
  SwitchGuard g(*this); params.replaceState(juce::ValueTree::fromXml(x));
 }
 void readDynamics(){
  dynOn=raw("dynon")>.5f && !perfOff && raw("bypdyn")<.5f; if(!dynOn)return;
  dyn[0]={raw("leadint"),raw("leadscale"),int(raw("leadvmin")),int(raw("leadvmax")),raw("leadattack")};
  dyn[1]={raw("ensint"),raw("ensscale"),int(raw("ensvmin")),int(raw("ensvmax")),raw("ensattack")};
 }
 // player<0: a channel without a known saxophone (v0.3.4 mode with 5+ voices).
 int applyDynamics(int player,bool lead,int v,bool adapted){
  if(!dynOn)return v;
  const auto& profile=bbv::playerProfiles[size_t(std::max(0,player))];
  const float trim=player<0||adapted||live[size_t(attackOnAt[size_t(player)])]<.5f?1.f:live[size_t(attackTrimAt[size_t(player)])];
  const int w=bbv::roleVelocity(v,dyn[lead?0:1],profile,trim);
  shownDyn[lead?0:1].store((v<<8)|w); return w;
 }
 // v0.3.4 path, used for ATTB with both independent modes off.
 void processLegacy(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi){
  int mode=voicingOff?0:int(raw("mode")), count=int(raw("voices")), first=int(raw("channel"))-1;
  bool fill=raw("fill")>0.5f && !voicingOff;
  bool smart=raw("smart")>0.5f, legato=raw("legato")>0.5f, range=raw("range")>0.5f, lead=raw("lead")>0.5f;
  int leader=std::min(std::min(count,16-first)-1,leadRole(0));
  int style=voicingOff?0:int(raw("style"));
  int flags=512*style+int(smart)+2*int(legato)+4*int(range)+8*int(lead)+16*leader;
  auto val=[&](const char* id){return raw(id);};
  bool human=!humanOff && val("human")>.5f && val("organic")<=.5f; auto preset=Performance::presets[int(val("preset"))];
  int block=audio.getNumSamples();
  const float attackMix=val("attackmix");
  bbv::JazzProfile activeJazzProfile{};
  const bool adaptive=!attackOff && val("jazzattack")>.5f && count==4 && attackMix>0.f && bbv::jazzProfile(int(val("preset")),activeJazzProfile);
  const bool protectVelocity=val("velprotect")>.5f;
  std::array<bool,4> attackOn{};
  std::array<float,4> attackTrim{};
  for(int i=0;i<4;++i){
   attackOn[i]=live[size_t(attackOnAt[size_t(i)])]>.5f;
   attackTrim[i]=live[size_t(attackTrimAt[size_t(i)])];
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
    v=applyDynamics(player>=0&&player<4?player:-1,player==leader,v,adaptivePlayer);
    if(player>=0&&player<4)strikeVelocity[size_t(player)].store(v);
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
  for(int i=0;i<bbv::kPlayers;++i)sounding[size_t(i)].store(i<4&&first+i<16?uint32_t(active[first+i]+1):0u);
  activePlayers.store(0xFu); organicLead.store(leader>=0&&leader<4?leader:-1); legacyMask=0; for(int c=first;c<std::min(16,first+count);++c)legacyMask|=1u<<c;
  clock+=block;midi.swapWith(out);
 }
 // ---- v0.3.5a section path --------------------------------------------------
 bbv::EngineSettings engineSettings() const {
  bbv::EngineSettings s; auto samples=[&](float ms){return int64_t(sampleRate*ms/1000);};
  s.section=int(raw("section")); s.sustain=raw("indepsustain")>.5f&&raw("bypsustain")<.5f; s.lead=raw("indeplead")>.5f&&raw("byplead")<.5f; s.leadRole=leadRole(s.section);
  s.mode=int(raw("mode")); s.style=int(raw("style")); s.fill=raw("fill")>.5f; s.smart=raw("smart")>.5f; s.legato=raw("legato")>.5f; s.range=raw("range")>.5f;
  if(raw("bypvoicing")>.5f){s.mode=0;s.style=0;s.fill=false;}
  s.retrigger=raw("retrigger")>.5f; s.soloLead=raw("lead")>.5f; s.soloOverlap=samples(raw("overlap"));
  s.leadOverlap=samples(raw("leadoverlap")); s.settle=samples(raw("settlems")); s.chordWindow=samples(35.f);
  constexpr bbv::LeadStrategy rules[]={bbv::LeadStrategy::HighestHeld,bbv::LeadStrategy::LowestHeld,bbv::LeadStrategy::Intelligent,bbv::LeadStrategy::KeyboardSplit,bbv::LeadStrategy::InputChannel,bbv::LeadStrategy::Pianist};
  s.strategy=rules[int(raw("melody"))]; s.splitNote=int(raw("splitnote")); s.splitBelow=raw("splitbelow")>.5f; s.leadInputChannel=int(raw("leadchannel"))-1;
  s.position=bbv::HarmonyPosition(int(raw("harmonypos"))); s.minChord=int(raw("minchord")); s.simultaneous=samples(15.f); s.melodyMemory=samples(2000.f);
  if(s.strategy==bbv::LeadStrategy::Pianist && raw("bypdetect")>.5f) s.strategy=bbv::LeadStrategy::HighestHeld;
  s.detect=(raw("detect")>.5f || s.strategy==bbv::LeadStrategy::Pianist) && raw("bypdetect")<.5f;
  if(s.detect){s.leadOverlap=samples(raw("legatotol"));s.chordWindow=samples(raw("chordwin"));}
  s.ranges[bbv::S1]={int(raw("sopranolow")),int(raw("sopranohigh"))};
  return s;
 }
 // The instrument that leads; independent of how the melody note is found.
 int leadRole(int section) const {const int m=int(raw("leadinst"));return m?bbv::roleOf(section,bbv::leadMenu[size_t(m-1)]):int(raw("leader"))-1;}
 void queueFlush(){
  for(int c=0;c<16;++c){if(!wasEngine && active[size_t(c)]>=0)flushMask[size_t(active[size_t(c)])]|=uint16_t(1u<<c);
   if(wasEngine && c<bbv::kPlayers && engine.voice(c).pitch>=0)flushMask[size_t(engine.voice(c).pitch)]|=uint16_t(1u<<c);}
  active.fill(-1);
 }
 void emitFlush(){for(int k=0;k<128;++k){auto& mask=flushMask[size_t(k)];if(!mask)continue;for(int c=0;c<16;++c)if(mask>>c&1)out.addEvent(juce::MidiMessage::noteOff(c+1,k),0);mask=0;}}
 // Last controller values, so that a player joining later has the same
 // expression, wheel and bend as the rest. Also keeps note ownership while the
 // v0.3.4 path is active, for a clean hand-over.
 void trackInput(const juce::MidiBuffer& midi,bool useEngine){
  if(!useEngine)for(const auto meta:midi){const auto m=meta.getMessage();
   if(m.isNoteOnOrOff()){auto& mask=inputMask[size_t(m.getNoteNumber())];const uint16_t bit=uint16_t(1u<<(m.getChannel()-1));if(m.isNoteOn())mask|=bit;else mask&=uint16_t(~bit);}
   else if(m.isAllNotesOff()||m.isAllSoundOff())inputMask.fill(0);
   else observeController(m);}
 }
 void observeController(const juce::MidiMessage& m){
  noteExpression(m);
  if(m.isController()){const int cc=m.getControllerNumber();if(cc==121){chaseCC.fill(-1);chaseBend=chasePressure=-1;}else if(cc<120)chaseCC[size_t(cc)]=m.getControllerValue();}
  else if(m.isPitchWheel())chaseBend=m.getPitchWheelValue();
  else if(m.isChannelPressure())chasePressure=m.getChannelPressureValue();
 }
 // Expression as it reaches the plugin, for the organic engine only.
 static constexpr int exprCC[]={1,2,7,11}; // index 4: channel pressure
 void noteExpression(const juce::MidiMessage& m){
  if(m.isChannelPressure())exprSeen[4].store(m.getChannelPressureValue());
  else if(m.isController())for(int i=0;i<4;++i)if(m.getControllerNumber()==exprCC[i]){exprSeen[size_t(i)].store(m.getControllerValue());if(i==1||i==3)exprAuto.store(i);}
 }
 int expressionInput() const {const int s=int(now("exprsource"));const int i=s?s-1:exprAuto.load();return i<0?-1:exprSeen[size_t(i)].load();} // -1 = nothing arrived
 void leavePlayer(int c,int pos){
  if(chaseCC[64]>=64)out.addEvent(juce::MidiMessage::controllerEvent(c+1,64,0),pos);
  if(chaseBend>=0&&chaseBend!=8192)out.addEvent(juce::MidiMessage::pitchWheel(c+1,8192),pos);
 }
 void joinPlayer(int c,int pos){
  for(int cc=1;cc<120;++cc){ // no bank select, data entry or (N)RPN
   if(chaseCC[size_t(cc)]<0||cc==6||cc==32||cc==38||(cc>=96&&cc<=101))continue;
   out.addEvent(juce::MidiMessage::controllerEvent(c+1,cc,chaseCC[size_t(cc)]),pos);}
  if(chaseBend>=0)out.addEvent(juce::MidiMessage::pitchWheel(c+1,chaseBend),pos);
  if(chasePressure>=0)out.addEvent(juce::MidiMessage::channelPressureChange(c+1,chasePressure),pos);
 }
 void legacyToEngine(const bbv::EngineSettings& s){
  engine.reset(s); const unsigned now=bbv::sectionMask(s.section);
  for(int k=0;k<128;++k)if(inputMask[size_t(k)])engine.adoptKey(k,inputMask[size_t(k)],velocity[size_t(k)],clock);
  for(int c=0;c<16;++c){const bool stays=c<bbv::kPlayers&&(now>>c&1u);if(active[size_t(c)]<0)continue;
   if(stays)engine.adoptVoice(c,active[size_t(c)],clock);else out.addEvent(juce::MidiMessage::noteOff(c+1,active[size_t(c)]),0);}
  for(int c=0;c<16;++c)if((legacyMask&~now)>>c&1u)leavePlayer(c,0);
  for(int c=0;c<bbv::kPlayers;++c)if((now&~legacyMask)>>c&1u)joinPlayer(c,0);
  engine.finishAdoption(clock); active.fill(-1);
 }
 void engineToLegacy(){
  const int first=int(raw("channel"))-1,count=int(raw("voices")); unsigned now=0;for(int c=first;c<std::min(16,first+count);++c)now|=1u<<c;
  const unsigned before=engine.activeMask(); active.fill(-1);
  for(int k=0;k<128;++k){inputMask[size_t(k)]=engine.inputMask(k);held[size_t(k)]=inputMask[size_t(k)]!=0;if(held[size_t(k)])velocity[size_t(k)]=engine.keyVelocity(k);}
  for(int p=0;p<bbv::kPlayers;++p){const int note=engine.voice(p).pitch;if(note<0)continue;
   if(now>>p&1u)active[size_t(p)]=note;else out.addEvent(juce::MidiMessage::noteOff(p+1,note),0);}
  for(int c=0;c<16;++c){if((before&~now)>>c&1u)leavePlayer(c,0);if((now&~before)>>c&1u)joinPlayer(c,0);}
  deadline=-1; latest=-1; previousMode=-1; // forces one legacy update at sample 0
 }
 void processSection(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi,const bbv::EngineSettings& s){
  const int block=audio.getNumSamples(), presetIndex=int(raw("preset"));
  const auto preset=Performance::presets[presetIndex];
  const float attackMix=raw("attackmix"), amount=raw("amount");
  bbv::JazzProfile unused{};
  const bool human=!humanOff && raw("human")>.5f && raw("organic")<=.5f, protectVelocity=raw("velprotect")>.5f;
  const bool adaptive=!attackOff && raw("jazzattack")>.5f && attackMix>0.f && bbv::jazzProfile(presetIndex,unused);
  if(!adaptive)velocityContext.reset();
  auto drain=[&]{
   for(const auto& e:engine){const int pos=std::clamp(int(e.time-clock),0,std::max(0,block-1));
    switch(e.type){
     case bbv::EngineEvent::NoteOff: out.addEvent(juce::MidiMessage::noteOff(e.player+1,e.pitch),pos); break;
     case bbv::EngineEvent::Deactivated: leavePlayer(e.player,pos); break;
     case bbv::EngineEvent::Activated: joinPlayer(e.player,pos); break;
     case bbv::EngineEvent::NoteOn: {
      if(human)perf.start(e.player,preset.rate);
      int v=e.velocity;
      const bool adapted=adaptive && live[size_t(attackOnAt[size_t(e.player)])]>.5f;
      if(adapted)
       v=bbv::adaptiveVelocityFor(v,presetIndex,bbv::playerProfiles[size_t(e.player)],e.solo,attackMix,live[size_t(attackTrimAt[size_t(e.player)])],
                                  protectVelocity,velocityContext,attackRng.random()*amount);
      v=applyDynamics(e.player,e.player==engine.performanceLead(),v,adapted);
      strikeVelocity[size_t(e.player)].store(v);
      out.addEvent(juce::MidiMessage::noteOn(e.player+1,e.pitch,(juce::uint8)v),pos);
     } break;
    }}
   engine.clearEvents();
  };
  if(!wasEngine)legacyToEngine(s); else engine.setSettings(s,clock);
  drain();
  int pending=-1,sum=0,strikes=0;
  auto finish=[&]{
   if(pending<0)return;
   velocityContext.expire(clock+pending,sampleRate);
   engine.commit(clock+pending); drain();
   if(adaptive&&strikes>0)velocityContext.observe(sum/strikes,clock+pending);
   sum=strikes=0; pending=-1;
  };
  for(const auto meta:midi){const auto m=meta.getMessage();const int pos=meta.samplePosition;
   if(pending>=0&&pos!=pending)finish();
   if(pending<0){engine.advance(clock+pos);drain();}
   if(m.isNoteOn()){engine.noteOn(m.getChannel()-1,m.getNoteNumber(),m.getVelocity());sum+=m.getVelocity();++strikes;pending=pos;}
   else if(m.isNoteOff()){engine.noteOff(m.getChannel()-1,m.getNoteNumber());pending=pos;}
   else if(m.isAllNotesOff()||m.isAllSoundOff()){engine.allOff(clock+pos);drain();velocityContext.reset();sum=strikes=0;pending=-1;}
   else if(m.isController()||m.isPitchWheel()||m.isChannelPressure()){observeController(m);
    for(int p=0;p<bbv::kPlayers;++p)if(engine.activeMask()>>p&1u){auto copy=m;copy.setChannel(p+1);out.addEvent(copy,pos);}}
  }
  finish();
  if(block>0){engine.advance(clock+block-1);drain();}
  if(block>0)for(int c=0;c<16;++c){
   if(human && c<bbv::kPlayers && engine.voice(c).pitch>=0){float pitch=perf.tick(c,float(block/sampleRate),preset.cents*raw("cents"),preset.depth*raw("depth"),raw("onset")/1000,amount);out.addEvent(juce::MidiMessage::pitchWheel(c+1,Performance::bend(pitch,raw("bendrange"))),block-1);}
   else if(wasHuman)out.addEvent(juce::MidiMessage::pitchWheel(c+1,8192),block-1);}
  wasHuman=human;
  for(int p=0;p<bbv::kPlayers;++p){const auto& v=engine.voice(p);sounding[size_t(p)].store(v.pitch<0?0u:(v.generation<<8)|uint32_t(v.pitch+1));}
  activePlayers.store(engine.activeMask()); organicLead.store(engine.performanceLead()); shownLead.store(engine.leadPlayer()); shownExceptions.store(engine.commonToneExceptions());
  clock+=block; midi.swapWith(out);
 }
public:
 // For the diagnostic strip; message thread only.
 juce::String describe() const {
  const int section=int(now("section")); const auto& cfg=bbv::sections[size_t(section)]; const bool leadOn=now("indeplead")>.5f&&now("byplead")<.5f, sectionMode=section!=0||(now("indepsustain")>.5f&&now("bypsustain")<.5f)||leadOn;
  if(bypassed.load())return "FULL MIDI BYPASS: input goes out unchanged, no voicing, no generated CC.\nOnly the instrument on the input MIDI channel plays.";
  juce::String s; s<<"Section "<<cfg.name<<(sectionMode?"  |  section engine":"  |  v0.3.4 compatible path");
  if(now("organic")>.5f||now("cctest")>.5f)s<<"  |  bigband port: "<<(midiDevice?"open":"NOT FOUND");
  if(now("bypassperf")>.5f)s<<"  |  PERFORMANCE BYPASS";
  s<<"\n";
  for(int i=0;i<cfg.count;++i){const int p=cfg.players[size_t(i)];const int note=int(sounding[size_t(p)].load()&255u)-1;
   s<<bbv::playerCode[size_t(p)]<<" ch"<<(p+1)<<": "<<(note<0?juce::String("-"):juce::MidiMessage::getMidiNoteName(note,true,true,5))<<(sectionMode&&leadOn&&shownLead.load()==p?" LEAD":"")<<(i+1<cfg.count?"    ":"\n");}
  if(leadOn){static const char* rules[]={"highest note","lowest note","intelligent (heuristic)","keyboard split","separate MIDI channel","pianist (top voice lock)"};
   s<<"Lead: "<<bbv::playerProfiles[size_t(std::max(0,shownLead.load()))].name<<", melody = "<<rules[int(now("melody"))]<<((now("detect")>.5f||int(now("melody"))==5)&&now("bypdetect")<.5f?", chord detection on":"");
   if(const int m=int(now("leadinst")))if(!(bbv::sectionMask(section)>>bbv::leadMenu[size_t(m-1)]&1u))s<<"  ("<<bbv::playerProfiles[size_t(bbv::leadMenu[size_t(m-1)])].name<<" is not in "<<cfg.name<<", stand-in plays)";
   s<<"\n";}
  s<<"Attack curve: Alto 1 measured, all others ESTIMATED from Alto 1.  Soprano range ESTIMATED.";
  if(now("organic")>.5f&&now("orgmode")>.5f){const int x=expressionInput();s<<"\nOrganic 2.0: expression input "<<(x<0?"NOT ARRIVING, using "+juce::String(int(now("exprfixed")*100))+" %":juce::String(x)+" / 127");}
  if(now("dynon")>.5f){s<<"\nDynamics"<<(now("bypdyn")>.5f||now("bypassperf")>.5f?" (bypassed)":"")<<", last note:";
   for(int g=0;g<2;++g){const int x=shownDyn[size_t(g)].load();s<<(g?"   Ensemble ":"  Lead ");if(!x)s<<"-";else s<<"velocity "<<(x>>8)<<" -> "<<(x&255)<<" (rise ~"<<juce::String(bbv::riseForVelocity(float(x&255),bbv::playerProfiles[0]),0)<<" ms)";}}
  if(shownExceptions.load())s<<"  Common-tone range exceptions: "<<int(shownExceptions.load());
  return s;
 }
private:
 std::array<std::atomic<int>,5> exprSeen{}; std::atomic<int> exprAuto{-1}, organicLead{0};
 std::array<std::atomic<int>,bbv::kPlayers> strikeVelocity{};
 bbv::OrganicMotor motor; bool motorRunning=false; int motorSeed=-1; // message thread
 bbv::VoiceEngine engine;
 bool dynOn=false; std::array<bbv::RoleDynamics,2> dyn{}; std::array<std::atomic<int>,2> shownDyn{};

 std::array<int,bbv::kPlayers> attackOnAt{}, attackTrimAt{}; bool perfOff=false,attackOff=false,humanOff=false,voicingOff=false,adoptAfterBypass=false;
 std::array<uint16_t,128> inputMask{}, passMask{}, flushMask{};
 std::array<int,128> chaseCC=[]{std::array<int,128> a{};a.fill(-1);return a;}();
 int chaseBend=-1,chasePressure=-1; bool wasEngine=false,wasBypassed=false; unsigned legacyMask=0xFu;
 std::atomic<bool> resetRequested{false},bypassed{false};
 std::atomic<unsigned> activePlayers{0xFu}; std::atomic<int> shownLead{-1}; std::atomic<uint32_t> shownExceptions{0};
 // Message-thread-only device access: no OS MIDI calls in processBlock.
 std::unique_ptr<juce::MidiOutput> midiDevice;
 double testStart=0, nextRetry=0;
 int lastSent=-1;
 Organic organic; std::array<std::atomic<uint32_t>,bbv::kPlayers> sounding; std::array<int,bbv::kCcCount> lastCC{}; int lastTarget=-1; double lastTick=0; bool wasTest=false;
 void timerCallback() override {
  const double now=juce::Time::getMillisecondCounterHiRes();
  auto now_=[&](const char* id){return params.getRawParameterValue(id)->load()>.5f;};
  const bool off=bypassed.load() || now_("bypassfull");
  bool test=now_("cctest") && !off;
  bool automatic=now_("organic") && !off && !now_("bypassperf") && !now_("byporganic");
  if(!automatic || test || !now_("orgmode"))motorRunning=false;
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
   const unsigned playing=activePlayers.load();
   if(now_("orgmode")){
    const int seed=int(val("orgseed"));
    if(!motorRunning||seed!=motorSeed){motor.reset(seed?uint32_t(seed):uint32_t(juce::Random::getSystemRandom().nextInt())|0x80000000u);motorRunning=true;motorSeed=seed;}
    const int heard=expressionInput(); const auto style=Performance::presets[int(val("preset"))];
    bbv::MotorSettings s; for(int k=0;k<6;++k){const juce::String id(k);s.p[size_t(k)]={val("auto"+id)>.5f,val("min"+id),val("max"+id),val("speed"+id),val("smooth"+id),val("inten"+id),val("expr"+id)};}
    s.coupling=val("orgcouple");s.onset=val("onset")/1000.f;s.vibLow=val("viblow");s.vibHigh=val("vibhigh");s.vibCurve=val("vibcurve");s.styleRate=style.rate;s.styleDepth=style.depth;
    std::array<bbv::MotorNote,bbv::kPlayers> notes{}; for(int i=0;i<bbv::kPlayers;++i){const uint32_t state=sounding[size_t(i)].load();notes[size_t(i)]={int(state&255u)-1,state>>8,strikeVelocity[size_t(i)].load(),organicLead.load()==i};}
    const auto values=motor.tick(dt,heard<0?val("exprfixed"):float(heard)/127.f,playing,notes,s);
    for(int i=0;i<bbv::kPlayers;++i)for(int k=0;k<6;++k){const int j=bbv::ccFor(i,k)-20,v=values[size_t(i)][size_t(k)];if(v>=0&&v!=lastCC[size_t(j)])midiDevice->sendMessageNow(juce::MidiMessage::controllerEvent(1,20+j,v));lastCC[size_t(j)]=v;}
    return;
   }
   for(int i=0;i<bbv::kPlayers;++i){
    // Players outside the section get nothing; they are refreshed on return.
    if(!(playing>>i&1u)){for(int k=0;k<6;++k)lastCC[size_t(bbv::ccFor(i,k)-20)]=-1;continue;}
    const uint32_t state=sounding[size_t(i)].load();
    auto values=organic.tick(i,int(state&255u)-1,dt,int(val("preset")),val("amount"),val("onset")/1000.f,state>>8);
    for(int k=0;k<6;++k){auto id=juce::String(k);int j=bbv::ccFor(i,k)-20;if(val("auto"+id)<.5f){lastCC[j]=-1;continue;}
     float lo=val("min"+id),hi=val("max"+id);if(lo>hi)std::swap(lo,hi);
     int v=int(127.f*(lo+(hi-lo)*values[k])+.5f);
     if(v!=lastCC[j]){midiDevice->sendMessageNow(juce::MidiMessage::controllerEvent(1,20+j,v));lastCC[j]=v;}
    }
   }return;
  }
  if(!wasTest){testStart=now;lastSent=-1;}wasTest=true;
  const double phase=std::fmod((now-testStart)/3000.0,1.0);
  const int value=int(127.0*(1.0-std::abs(2.0*phase-1.0))+.5);
  int target=int(params.getRawParameterValue("cctarget")->load());
  if(target>=bbv::kCcCount)target=int((now-testStart)/3000.0)%bbv::kCcCount;
  if(target!=lastTarget){lastTarget=target;lastSent=-1;}
  if(value!=lastSent){
   midiDevice->sendMessageNow(juce::MidiMessage::controllerEvent(1,20+target,value));
   lastSent=value;
  }
 }

 bbv::VelocityContext velocityContext; Performance attackRng;
 Performance perf; double sampleRate=44100; int64_t clock=0,deadline=-1; int latest=-1; bool wasHuman=false;
 std::array<bool,128> held{}; std::array<int,128> velocity{}; std::array<int,16> active{}; juce::MidiBuffer out; int previousMode=-1,previousCount=-1,previousFirst=-1; bool previousFill=false; int previousFlags=-1;
};
#include "VoicerEditor.h"
juce::AudioProcessorEditor* Voicer::createEditor(){return new VoicerEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Voicer();}
