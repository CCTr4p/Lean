// Headless check: pushes a synthetic "voice" through the plugin, measures pitch correction,
// then renders the editor to PNG files.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

static float yinPitch (const std::vector<float>& x, int start, int len, double sr)
{
    const int maxTau = (int) (sr / 70), minTau = (int) (sr / 900);
    std::vector<float> d (maxTau + 1), cm (maxTau + 1);
    for (int t = 1; t <= maxTau; ++t) { float s = 0; for (int j = 0; j < len; ++j) { float v = x[start + maxTau + j] - x[start + maxTau + j - t]; s += v * v; } d[t] = s; }
    float run = 0; cm[0] = 1;
    for (int t = 1; t <= maxTau; ++t) { run += d[t]; cm[t] = d[t] * t / run; }
    for (int t = minTau; t < maxTau; ++t) if (cm[t] < 0.15f) { while (t + 1 < maxTau && cm[t + 1] < cm[t]) ++t; return (float) (sr / t); }
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String outDir = argc > 1 ? argv[1] : ".";
    const double sr = 44100;
    LeanAudioProcessor p;
    p.setPlayConfigDetails (2, 2, sr, 512);
    p.prepareToPlay (sr, 512);
    std::printf ("latency reported: %d samples\n", p.getLatencySamples());

    // voice-like signal: harmonics on a note that is 35 cents flat of A3 (220 Hz), plus a little vibrato
    const float f0 = 220.0f * std::pow (2.0f, -35.0f / 1200.0f);
    const int total = (int) (sr * 3);
    std::vector<float> in (total), out (total);
    double ph = 0;
    for (int i = 0; i < total; ++i)
    {
        const float vib = 1.0f + 0.004f * std::sin (2 * 3.14159f * 5.0f * i / (float) sr);
        ph += 2 * 3.14159265 * f0 * vib / sr;
        float v = 0; for (int h = 1; h <= 8; ++h) v += std::sin ((float) (h * ph)) / (float) h;
        in[i] = 0.25f * v;
    }

    auto run = [&] (const char* label)
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer mb;
        float peak = 0; bool bad = false;
        for (int pos = 0; pos < total; pos += 512)
        {
            const int n = std::min (512, total - pos);
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i) { buf.setSample (0, i, in[pos + i]); buf.setSample (1, i, in[pos + i]); }
            p.processBlock (buf, mb);
            for (int i = 0; i < n; ++i)
            {
                const float v = buf.getSample (0, i);
                out[pos + i] = v;
                if (! std::isfinite (v)) bad = true;
                peak = std::max (peak, std::abs (v));
            }
        }
        const float fi = yinPitch (in, (int) (sr * 2.0), 1200, sr), fo = yinPitch (out, (int) (sr * 2.0), 1200, sr);
        std::printf ("%-28s in %.2f Hz (%.1f ct vs A3) | out %.2f Hz (%.1f ct vs A3) | peak %.3f | finite %s\n", label,
                     fi, 1200 * std::log2 (fi / 220.0f), fo, 1200 * std::log2 (fo / 220.0f), peak, bad ? "NO" : "yes");
    };

    auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };

    lean::applyPreset (p.apvts, 5);   // Init
    set ("tune_amt", 0);  run ("Init (no tune)");
    // key A minor chromatic-ish: A is in A minor, so the 35 cents flat note should snap to 220 Hz
    set ("key", 9); set ("scale", 1); set ("tune_amt", 100); set ("tune_speed", 0);
    run ("Tune 100% hard, A minor");
    set ("tune_amt", 50); run ("Tune 50%");

    lean::applyPreset (p.apvts, 0);
    run ("Preset: Elektricke pole");
    for (int i = 1; i < lean::presetCount(); ++i) { lean::applyPreset (p.apvts, i); run (lean::presetName (i).toRawUTF8()); }

    // loud input: the limiter must hold the ceiling
    for (auto& v : in) v *= 6.0f;
    lean::applyPreset (p.apvts, 0);
    set ("lim_ceil", -1.0f); set ("lim_gain", 6.0f);
    run ("Loud input, ceiling -1 dB");
    std::printf ("ceiling -1 dB = %.3f linear\n", std::pow (10.0f, -1.0f / 20.0f));

    // prompt parser
    lean::applyPreset (p.apvts, 0);
    std::printf ("prompt -> %s\n", lean::applyPrompt (p.apvts, "tmavý široký hard tune F# minor trochu prostor").toRawUTF8());

    // GUI snapshots: {width, height, module}
    lean::applyPreset (p.apvts, 0);
    const int shots[][3] = { { 1000, 660, 0 }, { 1000, 660, 2 }, { 1000, 660, 7 }, { 850, 560, 8 }, { 1500, 900, 3 } };
    for (auto& sh : shots)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (sh[0], sh[1]);
        static_cast<lean::LeanEditor*> (ed.get())->selectModule (sh[2]);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer mb;
        for (int b = 0; b < 40; ++b) { for (int i = 0; i < 512; ++i) { buf.setSample (0, i, in[(b * 512 + i) % total] * 0.3f); buf.setSample (1, i, in[(b * 512 + i) % total] * 0.3f); } p.processBlock (buf, mb); }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (outDir + "/lean_" + juce::String (sh[0]) + "x" + juce::String (sh[1]) + "_m" + juce::String (sh[2]) + ".png");
        juce::FileOutputStream fo (f); fo.setPosition (0); fo.truncate();
        juce::PNGImageFormat().writeImageToStream (img, fo);
    }
    return 0;
}
