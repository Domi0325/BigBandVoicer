#pragma once
// v0.3.5a - single source of truth in code for integration/ROUTING_CONTRACT.json.
// JUCE-free. tests/check_contract.py verifies these tables against the JSON.
#include <array>
#include <cstdint>
#include "JazzAttack.h"

namespace bbv {
// Stable physical identity. PlayerID never depends on musical rank, and
// MIDI note channel == PlayerID + 1. IDs 0..3 match the v0.3.4 parameter
// suffixes (attackon0..3, attacktrim0..3) and CC order.
enum PlayerID : int { A1=0, T1=1, T2=2, B1=3, A2=4, A3=5, S1=6 };
inline constexpr int kPlayers=7, kMaxSection=6, kSections=8, kCcGroups=6, kCcCount=42;
inline constexpr std::array<const char*,kPlayers> playerCode{"A1","T1","T2","B1","A2","A3","S1"};

struct SectionConfig { const char* name; int count; std::array<int,kMaxSection> players; }; // high to low role
inline constexpr std::array<SectionConfig,kSections> sections{{
    {"ATTB",4,{A1,T1,T2,B1,-1,-1}},
    {"AATB",4,{A1,A2,T1,B1,-1,-1}},
    {"SATB",4,{S1,A1,T1,B1,-1,-1}},
    {"AATTB",5,{A1,A2,T1,T2,B1,-1}},
    {"SATTB",5,{S1,A1,T1,T2,B1,-1}},
    {"SAATB",5,{S1,A1,A2,T1,B1,-1}},
    {"SAATTB",6,{S1,A1,A2,T1,T2,B1}},
    {"AAATTB",6,{A1,A2,A3,T1,T2,B1}}
}};
inline constexpr unsigned sectionMask(int section) noexcept {
    unsigned m=0;
    for(int i=0;i<sections[size_t(section)].count;++i) m|=1u<<sections[size_t(section)].players[size_t(i)];
    return m;
}

// CC20..43 keep the v0.3.4 order; CC44..61 are the three added players.
inline constexpr int ccFor(int player,int group) noexcept {
    return player<4 ? 20+group*4+player : 44+group*3+(player-4);
}
inline constexpr std::array<const char*,kCcGroups> ccGroupName{
    "Vibrato depth","Vibrato rate","Dynamic pitch","Breath noise","Growl","Key noise"};

// Role of an instrument in a section, or of its closest stand-in when it does not
// play there: same family first, otherwise the top voice.
inline constexpr int roleOf(int section,int player) noexcept {
    const auto& s=sections[size_t(section)];
    for(int i=0;i<s.count;++i) if(s.players[size_t(i)]==player) return i;
    const int stand[2]={player==A2||player==A3||player==S1?int(A1):player==T2?int(T1):-1, player==A3?int(A2):-1};
    for(int k=1;k>=0;--k) for(int i=0;i<s.count;++i) if(stand[k]>=0 && s.players[size_t(i)]==stand[k]) return i;
    return 0;
}
// Order of the "Lead instrument" menu.
inline constexpr std::array<int,kPlayers> leadMenu{S1,A1,A2,A3,T1,T2,B1};

struct Range { int lo, hi; };
// Concert MIDI pitch. A/T/B values are the conservative v0.3.4 ranges. The
// soprano range is an ESTIMATE (owner approved, provisional); the plugin
// exposes it as two parameters.
inline constexpr Range sopranoEstimate{56,87};
inline constexpr std::array<Range,kPlayers> defaultRanges{{
    {49,80},{44,75},{44,75},{36,67},{49,80},{49,80},sopranoEstimate}};
inline constexpr std::array<bool,kPlayers> rangeIsEstimate{false,false,false,false,false,false,true};

// The measured Alto 1 curve is the provisional reference for everyone else.
// Alto 2/3 are the same SWAM model but were not measured separately.
inline constexpr std::array<InstrumentProfile,kPlayers> playerProfiles{{
    {"Alto 1",true,altoRise},{"Tenor 1",false,altoRise},{"Tenor 2",false,altoRise},
    {"Baritone",false,altoRise},{"Alto 2",false,altoRise},{"Alto 3",false,altoRise},
    {"Soprano",false,altoRise}}};
}
