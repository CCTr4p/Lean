#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "BinaryData.h"

namespace lean
{
//==============================================================================
namespace pal
{
    inline const juce::Colour voidc  { 0xff08040f };   // background
    inline const juce::Colour plum   { 0xff1a0f30 };   // panels
    inline const juce::Colour plum2  { 0xff2c1a52 };   // tracks, raised surfaces
    inline const juce::Colour deep   { 0xff6a3df0 };   // button / active fill
    inline const juce::Colour violet { 0xff8b5cff };
    inline const juce::Colour orchid { 0xffc792ff };
    inline const juce::Colour haze   { 0xffa393cc };   // secondary text
    inline const juce::Colour spark  { 0xfff5eeff };   // primary text
}

struct Fonts
{
    juce::Typeface::Ptr display, body, bold;
    static Fonts& get() { static Fonts f; return f; }
    juce::Font disp (float h) const { return juce::Font (juce::FontOptions (display).withHeight (h)); }
    juce::Font reg  (float h) const { return juce::Font (juce::FontOptions (body).withHeight (h)); }
    juce::Font semi (float h) const { return juce::Font (juce::FontOptions (bold).withHeight (h)); }
private:
    Fonts()
    {
        display = juce::Typeface::createSystemTypefaceFor (BinaryData::SyncopateBold_ttf, BinaryData::SyncopateBold_ttfSize);
        body    = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize);
        bold    = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize);
    }
};

//==============================================================================
class LeanLAF : public juce::LookAndFeel_V4
{
public:
    LeanLAF();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return Fonts::get().semi ((float) b.getHeight() * 0.46f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return Fonts::get().reg (16.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return Fonts::get().semi ((float) h * 0.42f); }
};

//==============================================================================
// Rotary + value + name. Double-click the knob to reset, double-click the value to type one.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, bool mini = false);
    void resized() override;
    void refresh();
    void setScale (float s) { scale = s; resized(); }
    juce::Slider slider;
private:
    juce::RangedAudioParameter* param;
    juce::Label value, name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    bool isMini; float scale = 1.0f;
};

class ChoiceBox : public juce::Component
{
public:
    ChoiceBox (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label);
    void resized() override;
    void setScale (float s) { scale = s; name.setFont (Fonts::get().reg (12.5f * s)); resized(); }
    juce::ComboBox box;
private:
    juce::Label name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    float scale = 1.0f;
};

class PowerSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    PowerSwitch (juce::AudioProcessorValueTreeState&, const juce::String& id);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setScale (float s) { scale = s; }
    bool isOn() const { return on; }
private:
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::ParameterAttachment> att;
    bool on = true; float scale = 1.0f;
};

//==============================================================================
// The ten modules in signal order. Click to open one, click the dot to switch it off.
class ChainStrip : public juce::Component
{
public:
    explicit ChainStrip (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setSelected (int i) { selected = i; repaint(); }
    std::function<void (int)> onSelect;
private:
    juce::Rectangle<float> nodeBounds (int i) const;
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> atts;
    std::vector<bool> enabled;
    int selected = 0;
};

//==============================================================================
// Two poles, input on the left and output on the right, with field lines between them.
// The lines swell and ripple with the output level. A quiet spectrum sits underneath.
class FieldViz : public juce::Component, private juce::Timer
{
public:
    explicit FieldViz (LeanAudioProcessor&);
    ~FieldViz() override { stopTimer(); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    LeanAudioProcessor& proc;
    juce::dsp::FFT fft { 11 };
    std::array<float, 4096> fftData {};
    static constexpr int numBands = 56;
    std::array<float, numBands> bands {};
    float inLvl = 0, outLvl = 0, phase = 0, energy = 0;
};

//==============================================================================
class LeanEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LeanEditor (LeanAudioProcessor&);
    ~LeanEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectModule (int i);
private:
    struct Item { int module; bool combo; std::unique_ptr<Knob> knob; std::unique_ptr<ChoiceBox> choice; };

    void timerCallback() override;
    void runPrompt();

    LeanAudioProcessor& proc;
    LeanLAF laf;
    FieldViz viz;
    ChainStrip strip;
    std::vector<Item> items;
    std::unique_ptr<PowerSwitch> power[10];
    Knob mixKnob, outKnob;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn, nextBtn, buildBtn;
    juce::TextEditor prompt;
    juce::Label feedback;
    juce::TooltipWindow tooltip { this, 600 };

    int selected = 0, lastProgram = -1;
    float s = 1.0f;
    juce::Rectangle<int> headerR, panelHeadR;
};
}
