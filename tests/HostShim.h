#pragma once
// Runs an unmodified Plugin.cpp inside real JUCE while replacing two OS services:
// the MIDI output device (records CCs) and the millisecond clock.
// Define PLUGIN_SOURCE as the quoted path of the Plugin.cpp under test.
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <map>
#include <set>
#include <random>
#include <string>
#include <iostream>
#include <fstream>
struct SentCC { int channel, cc, value; };
inline std::vector<SentCC> sentCCs; inline double fakeNowMs=1000; inline bool fakePort=true;
namespace juce {
struct ShimMidiOutput {
    static Array<MidiDeviceInfo> getAvailableDevices(){ Array<MidiDeviceInfo> a; a.add({"Other","x"}); if(fakePort) a.add({"BigBand","id"}); return a; }
    static std::unique_ptr<ShimMidiOutput> openDevice(const String& id){ return id=="id"?std::make_unique<ShimMidiOutput>():nullptr; }
    void sendMessageNow(const MidiMessage& m){ sentCCs.push_back({m.getChannel(),m.getControllerNumber(),m.getControllerValue()}); }
};
struct ShimTime { static double getMillisecondCounterHiRes(){ return fakeNowMs; } };
}
#define MidiOutput ShimMidiOutput
#define Time ShimTime
#define private public
#include PLUGIN_SOURCE
#undef private
#undef Time
#undef MidiOutput

struct Ev { int64_t t; juce::MidiMessage m; };
inline void setParam(Voicer& v,const juce::String& id,float x){ auto* p=v.params.getParameter(id); if(!p){ std::cerr<<"no parameter "<<id<<"\n"; std::exit(3);} p->setValueNotifyingHost(p->convertTo0to1(x)); }
inline float getParam(Voicer& v,const juce::String& id){ return v.params.getRawParameterValue(id)->load(); }
inline std::vector<Ev> runBlock(Voicer& v,int64_t start,int n,const std::vector<Ev>& in,bool bypass=false){
    juce::AudioBuffer<float> a(2,n); juce::MidiBuffer m; for(auto& e:in) if(e.t>=start&&e.t<start+n) m.addEvent(e.m,int(e.t-start));
    if(bypass) v.processBlockBypassed(a,m); else v.processBlock(a,m);
    std::vector<Ev> r; for(const auto x:m) r.push_back({start+x.samplePosition,x.getMessage()}); return r;
}
