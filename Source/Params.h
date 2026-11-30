#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace lean
{
struct CtlDef { bool combo; const char* id; const char* label; };
struct ModDef { const char* name; const char* blurb; const char* onId; std::vector<CtlDef> ctls; };

// The chain, in signal order. The editor builds its whole module UI from this table.
inline const std::vector<ModDef>& modules()
{
    static const std::vector<ModDef> m = {
        { "Tune",   "Snaps your voice to the key. Speed 0 is the hard robot sound.", "on_tune",
          { { false, "tune_amt", "Amount" }, { false, "tune_speed", "Speed" }, { true, "key", "Key" }, { true, "scale", "Scale" } } },
        { "Gate",   "Cuts the room noise between phrases.", "on_gate",
          { { false, "gate_thr", "Threshold" }, { false, "gate_rel", "Release" } } },
        { "EQ",     "Clears the mud and lifts the top so the voice sits above the 808.", "on_eq",
          { { false, "eq_hp", "Low cut" }, { false, "eq_mud", "Mud" }, { false, "eq_pres", "Presence" }, { false, "eq_air", "Air" } } },
        { "Comp",   "Evens out the level so every word stays up front.", "on_comp",
          { { false, "comp_thr", "Threshold" }, { false, "comp_ratio", "Ratio" }, { false, "comp_makeup", "Makeup" } } },
        { "De-ess", "Softens harsh S and T sounds.", "on_deess",
          { { false, "deess_amt", "Amount" }, { false, "deess_freq", "Frequency" } } },
        { "Drive",  "Adds grit and warmth.", "on_drive",
          { { false, "drive_amt", "Drive" } } },
        { "Double", "Adds wide doubles. The low end stays mono.", "on_double",
          { { false, "dbl_amt", "Amount" }, { false, "dbl_spread", "Spread" } } },
        { "Delay",  "Ping-pong echoes in time with your project tempo.", "on_delay",
          { { false, "dly_mix", "Mix" }, { true, "dly_div", "Time" }, { false, "dly_fb", "Feedback" }, { false, "dly_tone", "Tone" } } },
        { "Verb",   "Adds space. Pre-delay keeps the words clear.", "on_verb",
          { { false, "vrb_mix", "Mix" }, { false, "vrb_size", "Size" }, { false, "vrb_damp", "Damping" }, { false, "vrb_pre", "Pre-delay" } } },
        { "Limit",  "Pushes the level up and stops it at the ceiling.", "on_limit",
          { { false, "lim_gain", "Push" }, { false, "lim_ceil", "Ceiling" } } },
    };
    return m;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
