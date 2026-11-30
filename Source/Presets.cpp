#include "Presets.h"
#include <map>

namespace lean
{
namespace
{
    using Overrides = std::vector<std::pair<const char*, float>>;
    struct Preset { const char* name; Overrides values; };

    // Defaults (see Params.cpp) already match "Elektrické pole": D# minor, 1/8 delay, dark short verb.
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p = {
            { "Elektrické pole", {} },
            { "Lean Dark", { { "tune_amt", 55 }, { "tune_speed", 30 }, { "eq_mud", -4 }, { "eq_pres", 0.5f }, { "eq_air", 0 },
                             { "drive_amt", 20 }, { "dbl_amt", 40 }, { "dly_mix", 22 }, { "dly_div", 0 }, { "dly_fb", 45 },
                             { "vrb_mix", 24 }, { "vrb_size", 70 }, { "vrb_damp", 75 }, { "lim_gain", 2 } } },
            { "Hyper Tune", { { "tune_amt", 100 }, { "tune_speed", 0 }, { "eq_pres", 4.5f }, { "eq_air", 6 }, { "comp_ratio", 5 },
                              { "drive_amt", 35 }, { "dbl_amt", 55 }, { "dbl_spread", 14 }, { "dly_mix", 12 }, { "vrb_mix", 12 }, { "lim_gain", 4 } } },
            { "Clean Melodic", { { "tune_amt", 60 }, { "tune_speed", 45 }, { "drive_amt", 8 }, { "dbl_amt", 30 }, { "dly_mix", 12 }, { "dly_div", 2 },
                                 { "vrb_mix", 22 }, { "vrb_size", 65 }, { "eq_pres", 2 }, { "eq_air", 5 }, { "lim_gain", 2 } } },
            { "Raw Rage", { { "tune_amt", 25 }, { "tune_speed", 40 }, { "drive_amt", 55 }, { "comp_thr", -26 }, { "comp_ratio", 6 }, { "comp_makeup", 5 },
                            { "deess_amt", 55 }, { "dbl_amt", 18 }, { "dly_mix", 8 }, { "vrb_mix", 6 }, { "lim_gain", 5 },
                            { "eq_hp", 110 }, { "eq_mud", -4 }, { "eq_pres", 4 } } },
            { "Init", { { "tune_amt", 0 }, { "eq_mud", 0 }, { "eq_pres", 0 }, { "eq_air", 0 }, { "comp_thr", 0 }, { "comp_makeup", 0 },
                        { "deess_amt", 0 }, { "drive_amt", 0 }, { "dbl_amt", 0 }, { "dly_mix", 0 }, { "vrb_mix", 0 }, { "lim_gain", 0 } } },
        };
        return p;
    }

    void setParam (juce::AudioProcessorValueTreeState& s, const juce::String& id, float value)
    {
        if (auto* p = s.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    }

    float getParam (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        auto* p = s.getParameter (id);
        return p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f;
    }

    void nudge (juce::AudioProcessorValueTreeState& s, const char* id, float delta)
    {
        if (auto* p = s.getParameter (id))
            setParam (s, id, juce::jlimit (p->convertFrom0to1 (0.0f), p->convertFrom0to1 (1.0f), getParam (s, id) + delta));
    }
}

int presetCount() { return (int) presets().size(); }
juce::String presetName (int i) { return juce::String (juce::CharPointer_UTF8 (presets()[(size_t) juce::jlimit (0, presetCount() - 1, i)].name)); }

void applyPreset (juce::AudioProcessorValueTreeState& s, int index)
{
    index = juce::jlimit (0, presetCount() - 1, index);
    for (auto* p : s.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            r->beginChangeGesture();
            r->setValueNotifyingHost (r->getDefaultValue());
            r->endChangeGesture();
        }
    for (auto& kv : presets()[(size_t) index].values)
        setParam (s, kv.first, kv.second);
}

juce::String applyPrompt (juce::AudioProcessorValueTreeState& s, const juce::String& raw)
{
    const juce::String t = " " + raw.toLowerCase().replaceCharacters (juce::String (juce::CharPointer_UTF8 ("áčďéěíňóřšťúůýž")), "acdeeinorstuuyz") + " ";
    juce::StringArray done;

    auto has = [&] (std::initializer_list<const char*> words)
    {
        for (auto w : words) if (t.contains (w)) return true;
        return false;
    };

    // key, e.g. "f# minor", "a major", "c# moll"
    static const char* names[12] = { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
    auto words = juce::StringArray::fromTokens (t.trim(), " ,.;", "");
    for (int i = 0; i + 1 < words.size(); ++i)
    {
        juce::String w = words[i];
        if (words[i].length() == 2 && words[i][1] == 'b')   // flats -> sharps (eb -> d#)
        {
            static const std::map<juce::String, int> flats { { "db", 1 }, { "eb", 3 }, { "gb", 6 }, { "ab", 8 }, { "bb", 10 } };
            auto it = flats.find (words[i]);
            if (it != flats.end()) w = names[it->second];
        }
        for (int k = 0; k < 12; ++k)
            if (w == names[k])
            {
                const juce::String n = words[i + 1];
                const bool minor = n.startsWith ("min") || n.startsWith ("moll");
                const bool major = n.startsWith ("maj") || n.startsWith ("dur");
                if (minor || major)
                {
                    setParam (s, "key", (float) k);
                    setParam (s, "scale", minor ? 1.0f : 2.0f);
                    done.add (juce::String (names[k]).toUpperCase() + (minor ? " minor" : " major"));
                }
            }
    }

    if (has ({ "dark", "tmav", "temn", "warm", "hrej" }))                       { nudge (s, "eq_pres", -3); nudge (s, "eq_air", -3); nudge (s, "vrb_damp", 15); done.add ("dark"); }
    if (has ({ "bright", "jasn", "crisp", "airy", "vzdusn", "shiny" }))         { nudge (s, "eq_pres", 3); nudge (s, "eq_air", 4); done.add ("bright"); }
    if (has ({ "wide", "siroc", "stereo", "bigger" }))                          { nudge (s, "dbl_amt", 25); done.add ("wide"); }
    if (has ({ "mono", "narrow", "uzk" }))                                      { nudge (s, "dbl_amt", -30); done.add ("narrow"); }
    if (has ({ "wet", "space", "prostor", "mokr", "hall", "reverb" }))          { nudge (s, "vrb_mix", 12); nudge (s, "vrb_size", 15); done.add ("more space"); }
    if (has ({ "dry", "such", "tight", "close", "intim" }))                     { nudge (s, "vrb_mix", -12); nudge (s, "dly_mix", -10); done.add ("dry"); }
    if (has ({ "echo", "delay", "ozven" }))                                     { nudge (s, "dly_mix", 14); nudge (s, "dly_fb", 10); done.add ("more echo"); }
    if (has ({ "robot", "hard", "tvrd", "tpain", "t-pain", "autotune", "auto-tune", "hyper" }))
                                                                                { setParam (s, "tune_amt", 100); setParam (s, "tune_speed", 0); done.add ("hard tune"); }
    if (has ({ "natural", "prirozen", "soft", "jemn", "subtle" }))              { setParam (s, "tune_amt", 60); setParam (s, "tune_speed", 45); done.add ("natural tune"); }
    if (has ({ "gritty", "grit", "drsn", "dirty", "spin", "distort", "rage", "aggressive", "agres" }))
                                                                                { nudge (s, "drive_amt", 25); nudge (s, "comp_ratio", 1.5f); done.add ("gritty"); }
    if (has ({ "clean", "cist" }))                                              { setParam (s, "drive_amt", std::min (8.0f, getParam (s, "drive_amt"))); done.add ("clean"); }
    if (has ({ "loud", "hlasit", "punch" }))                                    { nudge (s, "lim_gain", 2.5f); nudge (s, "comp_makeup", 1); done.add ("louder"); }
    if (has ({ "lofi", "lo-fi", "vintage", "tape" }))                           { nudge (s, "eq_air", -5); nudge (s, "drive_amt", 15); done.add ("lo-fi"); }
    if (has ({ "lean", "drank", "dreamy", "ethereal", "snovy" }))               { nudge (s, "vrb_mix", 6); nudge (s, "dly_mix", 6); nudge (s, "eq_air", -2); done.add ("lean haze"); }

    return done.joinIntoString (", ");
}
}
