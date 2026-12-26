#pragma once
// Shared by the pure engine tests: plays the seven instruments and checks them.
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
