#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

LeanAudioProcessor::LeanAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LEAN", lean::createLayout())
{
}

bool LeanAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void LeanAudioProcessor::prepareToPlay (double sr, int block)
{
    currentSampleRate = sr;
    maxBlock = std::max (block, 64);

    pitch.prepare (sr);
    gate.prepare (sr);
    eq.prepare (sr);
    comp.prepare (sr);
    deess.prepare (sr);
    dbl.prepare (sr);
    delay.prepare (sr);
    verb.prepare (sr, maxBlock);
    limiter.prepare (sr);

    pitchLatency = pitch.latencySamples();
    limiterLatency = limiter.latencySamples();
    latL.prepare (pitchLatency + 8); latR.prepare (pitchLatency + 8);
    dryL.prepare (pitchLatency + limiterLatency + 8); dryR.prepare (pitchLatency + limiterLatency + 8);
    latL.reset(); latR.reset(); dryL.reset(); dryR.reset();
    dryBufL.assign ((size_t) maxBlock, 0.0f);
    dryBufR.assign ((size_t) maxBlock, 0.0f);
    lastOutGain = lean::dbToGain (raw ("out"));

    setLatencySamples (pitchLatency + limiterLatency);   // the host compensates, so Lean stays on the beat
}

void LeanAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    if (buffer.getNumChannels() < 2) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                lastBpm = juce::jlimit (40.0, 300.0, *bpm);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    for (int done = 0, n = buffer.getNumSamples(); done < n;)
    {
        const int m = std::min (maxBlock, n - done);
        processChunk (L + done, R + done, m);
        done += m;
    }
}

void LeanAudioProcessor::processChunk (float* L, float* R, int n)
{
    // --- meters (input)
    float pk = 0;
    for (int i = 0; i < n; ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
    smoothInLevel = std::max (pk, smoothInLevel * 0.92f);
    inLevel.store (smoothInLevel);

    // --- dry copy, delayed so it lines up with the processed signal
    for (int i = 0; i < n; ++i)
    {
        dryL.push (L[i]); dryR.push (R[i]);
        dryBufL[(size_t) i] = dryL.readInt (pitchLatency);
        dryBufR[(size_t) i] = dryR.readInt (pitchLatency);
    }

    // --- 1 Tune
    if (raw ("on_tune") > 0.5f)
    {
        pitch.setParams (raw ("tune_amt") * 0.01f, raw ("tune_speed"), (int) raw ("key"), (int) raw ("scale"));
        pitch.process (L, R, n);
        detectedMidi.store (pitch.detectedMidi.load());
        targetMidi.store (pitch.targetMidi.load());
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            latL.push (L[i]); latR.push (R[i]);
            L[i] = latL.readInt (pitchLatency);
            R[i] = latR.readInt (pitchLatency);
        }
        detectedMidi.store (-1.0f); targetMidi.store (-1.0f);
    }

    // --- 2 Gate
    if (raw ("on_gate") > 0.5f) { gate.set (raw ("gate_thr"), raw ("gate_rel")); gate.process (L, R, n); }

    // --- 3 EQ
    if (raw ("on_eq") > 0.5f) { eq.set (raw ("eq_hp"), raw ("eq_mud"), raw ("eq_pres"), raw ("eq_air")); eq.process (L, R, n); }

    // --- 4 Comp
    float gr = 0;
    if (raw ("on_comp") > 0.5f) { comp.set (raw ("comp_thr"), raw ("comp_ratio"), raw ("comp_makeup")); gr = comp.process (L, R, n); }
    compGR.store (gr);

    // --- 5 De-ess
    if (raw ("on_deess") > 0.5f) { deess.set (raw ("deess_amt") * 0.01f, raw ("deess_freq")); deess.process (L, R, n); }

    // --- 6 Drive
    if (raw ("on_drive") > 0.5f) { sat.set (raw ("drive_amt") * 0.01f); sat.process (L, R, n); }

    // --- 7 Double
    if (raw ("on_double") > 0.5f) { dbl.set (raw ("dbl_amt") * 0.01f, raw ("dbl_spread")); dbl.process (L, R, n); }

    // --- 8 Delay (tempo synced)
    if (raw ("on_delay") > 0.5f)
    {
        static const float beats[4] = { 1.0f, 0.5f, 0.75f, 0.25f };
        const float secs = (float) (60.0 / lastBpm) * beats[juce::jlimit (0, 3, (int) raw ("dly_div"))];
        delay.set (raw ("dly_mix") * 0.01f, secs, raw ("dly_fb") * 0.01f, raw ("dly_tone"));
        delay.process (L, R, n);
    }

    // --- 9 Verb
    if (raw ("on_verb") > 0.5f)
    {
        verb.set (raw ("vrb_mix") * 0.01f, raw ("vrb_size") * 0.01f, raw ("vrb_damp") * 0.01f, raw ("vrb_pre"));
        verb.process (L, R, n);
    }

    // --- dry / wet
    const float mix = raw ("mix") * 0.01f;
    if (mix < 0.999f)
        for (int i = 0; i < n; ++i)
        {
            L[i] = dryBufL[(size_t) i] * (1.0f - mix) + L[i] * mix;
            R[i] = dryBufR[(size_t) i] * (1.0f - mix) + R[i] * mix;
        }

    // --- 10 Limit (always runs, so latency never changes)
    limiter.set (raw ("lim_gain"), raw ("lim_ceil"), raw ("on_limit") > 0.5f);
    limiter.process (L, R, n);

    // --- output trim (ramped)
    const float g1 = lean::dbToGain (raw ("out"));
    for (int i = 0; i < n; ++i)
    {
        const float g = lastOutGain + (g1 - lastOutGain) * ((float) i / (float) n);
        L[i] *= g; R[i] *= g;
    }
    lastOutGain = g1;

    // --- meters (output) + scope for the editor
    float po = 0;
    int sp = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        po = std::max (po, std::max (std::abs (L[i]), std::abs (R[i])));
        scope[(size_t) (sp & 4095)] = 0.5f * (L[i] + R[i]);
        ++sp;
    }
    scopePos.store (sp, std::memory_order_release);
    smoothOutLevel = std::max (po, smoothOutLevel * 0.92f);
    outLevel.store (smoothOutLevel);
}

int LeanAudioProcessor::getNumPrograms() { return lean::presetCount(); }
const juce::String LeanAudioProcessor::getProgramName (int i) { return lean::presetName (i); }
void LeanAudioProcessor::setCurrentProgram (int i)
{
    currentProgram = juce::jlimit (0, lean::presetCount() - 1, i);
    lean::applyPreset (apvts, currentProgram);
}

void LeanAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void LeanAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, lean::presetCount() - 1, (int) tree.getProperty ("program", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* LeanAudioProcessor::createEditor() { return new lean::LeanEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LeanAudioProcessor(); }
