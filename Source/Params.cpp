#include "Params.h"

namespace lean
{
namespace
{
    enum class Fmt { Db, Pct, Ms, Hz, Ratio, Plain };

    juce::String format (Fmt f, float v)
    {
        switch (f)
        {
            case Fmt::Db:    return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
            case Fmt::Pct:   return juce::String (juce::roundToInt (v)) + " %";
            case Fmt::Ms:    return juce::String (juce::roundToInt (v)) + " ms";
            case Fmt::Hz:    return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
            case Fmt::Ratio: return juce::String (v, 1) + " : 1";
            default:         return juce::String (v, 1);
        }
    }

    float parse (Fmt f, const juce::String& t)
    {
        float v = t.retainCharacters ("0123456789.-").getFloatValue();
        if (f == Fmt::Hz && t.containsIgnoreCase ("k")) v *= 1000.0f;
        return v;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using PID = juce::ParameterID;
    juce::AudioProcessorValueTreeState::ParameterLayout L;

    auto flt = [&] (const char* id, const char* name, float lo, float hi, float step, float def, Fmt f, float skew = 1.0f)
    {
        L.add (std::make_unique<juce::AudioParameterFloat> (
            PID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step, skew), def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([f] (float v, int) { return format (f, v); })
                .withValueFromStringFunction ([f] (const juce::String& t) { return parse (f, t); })));
    };
    auto on = [&] (const char* id, const char* name) { L.add (std::make_unique<juce::AudioParameterBool> (PID { id, 1 }, name, true)); };
    auto choice = [&] (const char* id, const char* name, juce::StringArray items, int def)
    {
        L.add (std::make_unique<juce::AudioParameterChoice> (PID { id, 1 }, name, items, def));
    };

    flt ("mix", "Mix", 0, 100, 1, 100, Fmt::Pct);
    flt ("out", "Output", -12, 12, 0.1f, 0, Fmt::Db);

    on ("on_tune", "Tune on");
    choice ("key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 3);          // D# - from the reference track
    choice ("scale", "Scale", { "Chromatic", "Minor", "Major" }, 1);
    flt ("tune_amt", "Tune amount", 0, 100, 1, 70, Fmt::Pct);
    flt ("tune_speed", "Tune speed", 0, 200, 1, 15, Fmt::Ms);

    on ("on_gate", "Gate on");
    flt ("gate_thr", "Gate threshold", -80, -20, 0.5f, -55, Fmt::Db);
    flt ("gate_rel", "Gate release", 20, 500, 1, 140, Fmt::Ms, 0.5f);

    on ("on_eq", "EQ on");
    flt ("eq_hp", "Low cut", 40, 300, 1, 90, Fmt::Hz, 0.5f);
    flt ("eq_mud", "Mud", -9, 3, 0.1f, -3, Fmt::Db);
    flt ("eq_pres", "Presence", -3, 9, 0.1f, 3, Fmt::Db);
    flt ("eq_air", "Air", -6, 9, 0.1f, 4, Fmt::Db);

    on ("on_comp", "Comp on");
    flt ("comp_thr", "Comp threshold", -40, 0, 0.5f, -22, Fmt::Db);
    flt ("comp_ratio", "Comp ratio", 1.5f, 10, 0.1f, 4, Fmt::Ratio, 0.6f);
    flt ("comp_makeup", "Comp makeup", 0, 12, 0.1f, 4, Fmt::Db);

    on ("on_deess", "De-ess on");
    flt ("deess_amt", "De-ess amount", 0, 100, 1, 40, Fmt::Pct);
    flt ("deess_freq", "De-ess frequency", 3500, 11000, 10, 6800, Fmt::Hz, 0.6f);

    on ("on_drive", "Drive on");
    flt ("drive_amt", "Drive", 0, 100, 1, 25, Fmt::Pct);

    on ("on_double", "Double on");
    flt ("dbl_amt", "Double amount", 0, 100, 1, 35, Fmt::Pct);
    flt ("dbl_spread", "Double spread", 8, 40, 0.5f, 20, Fmt::Ms);

    on ("on_delay", "Delay on");
    flt ("dly_mix", "Delay mix", 0, 100, 1, 16, Fmt::Pct);
    choice ("dly_div", "Delay time", { "1/4", "1/8", "1/8 dotted", "1/16" }, 1);
    flt ("dly_fb", "Delay feedback", 0, 90, 1, 35, Fmt::Pct);
    flt ("dly_tone", "Delay tone", 1200, 12000, 10, 4500, Fmt::Hz, 0.5f);

    on ("on_verb", "Verb on");
    flt ("vrb_mix", "Verb mix", 0, 100, 1, 14, Fmt::Pct);
    flt ("vrb_size", "Verb size", 0, 100, 1, 55, Fmt::Pct);
    flt ("vrb_damp", "Verb damping", 0, 100, 1, 60, Fmt::Pct);
    flt ("vrb_pre", "Verb pre-delay", 0, 120, 1, 25, Fmt::Ms);

    on ("on_limit", "Limit on");
    flt ("lim_gain", "Limit push", 0, 12, 0.1f, 3, Fmt::Db);
    flt ("lim_ceil", "Limit ceiling", -6, -0.1f, 0.1f, -1.0f, Fmt::Db);

    return L;
}
}
