#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace lean
{
int presetCount();
juce::String presetName (int index);
void applyPreset (juce::AudioProcessorValueTreeState& apvts, int index);

// Turns a typed description ("dark wide hard tune") into parameter moves.
// Returns a short summary of what was applied, empty if nothing matched.
juce::String applyPrompt (juce::AudioProcessorValueTreeState& apvts, const juce::String& text);
}
