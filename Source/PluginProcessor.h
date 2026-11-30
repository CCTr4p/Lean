#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "DSP.h"
#include "Params.h"

class LeanAudioProcessor : public juce::AudioProcessor
{
public:
    LeanAudioProcessor();
    ~LeanAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Lean"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // read by the editor
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, compGR { 0.0f };
    std::atomic<float> detectedMidi { -1.0f }, targetMidi { -1.0f };
    std::array<float, 4096> scope {};
    std::atomic<int> scopePos { 0 };
    double currentSampleRate = 44100.0;

private:
    void processChunk (float* L, float* R, int n);
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    lean::PitchCorrector pitch;
    lean::Gate gate;
    lean::VocalEQ eq;
    lean::Compressor comp;
    lean::DeEsser deess;
    lean::Saturator sat;
    lean::Doubler dbl;
    lean::PingPongDelay delay;
    lean::ReverbFx verb;
    lean::Limiter limiter;
    lean::DelayLine latL, latR, dryL, dryR;
    std::vector<float> dryBufL, dryBufR;
    int pitchLatency = 0, limiterLatency = 0, maxBlock = 512;
    double lastBpm = 152.0;     // fallback tempo: the reference track runs at ~152 BPM
    float lastOutGain = 1.0f, smoothInLevel = 0, smoothOutLevel = 0;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LeanAudioProcessor)
};
