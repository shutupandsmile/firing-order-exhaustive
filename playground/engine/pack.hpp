// Engines from an optional pack (see ../pack/README.md). Without the folder there are none and everything else still works.
#pragma once
#include "thump.hpp"

// voice: fixed tone correction in dB on the equalizer's five bands, level: loudness after it, pistons: volume and pitch of each thump.
struct PackEngine { const char *id, *note; std::array<double, 5> voice; double level; Thump pop; std::vector<std::array<double, 2>> pistons; EngineSpec spec; };

#if __has_include("../pack/engines.hpp")
#include "../pack/engines.hpp"
#else
static const std::vector<PackEngine>& packEngines() { static const std::vector<PackEngine> none; return none; }
#endif
