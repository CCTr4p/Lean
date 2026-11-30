#include "PluginEditor.h"
#include "Presets.h"

namespace lean
{
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
namespace
{
    constexpr float kPiF = juce::MathConstants<float>::pi;

    juce::String noteName (float midi)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int m = (int) std::round (midi);
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }
}

//==============================================================================
// Look and feel
//==============================================================================
LeanLAF::LeanLAF()
{
    using CID = juce::PopupMenu;
    setColour (CID::backgroundColourId, pal::plum);
    setColour (CID::textColourId, pal::spark);
    setColour (CID::highlightedBackgroundColourId, pal::deep);
    setColour (CID::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ComboBox::textColourId, pal::spark);
    setColour (juce::ComboBox::arrowColourId, pal::orchid);
    setColour (juce::TextEditor::textColourId, pal::spark);
    setColour (juce::TextEditor::highlightColourId, pal::deep.withAlpha (0.6f));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::CaretComponent::caretColourId, pal::orchid);
    setColour (juce::Label::textColourId, pal::spark);
    setColour (juce::Label::textWhenEditingColourId, pal::spark);
    setColour (juce::Label::backgroundWhenEditingColourId, pal::plum2);
    setColour (juce::TooltipWindow::backgroundColourId, pal::plum2);
    setColour (juce::TooltipWindow::textColourId, pal::spark);
}

void LeanLAF::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& sl)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float dia = std::min (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float R = dia * 0.5f, thick = std::max (3.0f, R * 0.15f), arcR = R - thick * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const bool active = sl.isMouseOverOrDragging();

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, std::max (ang, a0 + 0.001f), true);

    g.setColour (pal::plum2);
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (pos > 0.0f)
    {
        g.setColour (pal::violet.withAlpha (active ? 0.34f : 0.2f));
        g.strokePath (val, juce::PathStrokeType (thick * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (pal::deep, c.x - arcR, c.y + arcR, pal::orchid, c.x + arcR, c.y - arcR, false));
        g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // cap
    const float capR = arcR - thick * 1.1f;
    g.setGradientFill (juce::ColourGradient (pal::plum2.brighter (0.25f), c.x, c.y - capR, pal::plum.darker (0.4f), c.x, c.y + capR, false));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2, capR * 2);
    g.setColour (pal::violet.withAlpha (0.28f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2, capR * 2, 1.0f);

    // pointer
    const float p0 = capR * 0.35f, p1 = capR * 0.85f;
    g.setColour (pal::spark);
    g.drawLine (c.x + p0 * std::sin (ang), c.y - p0 * std::cos (ang), c.x + p1 * std::sin (ang), c.y - p1 * std::cos (ang),
                std::max (2.0f, capR * 0.12f));
}

void LeanLAF::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    const float rad = (float) h * 0.32f;
    g.setColour (pal::plum);
    g.fillRoundedRectangle (r, rad);
    g.setColour (box.isPopupActive() || box.isMouseOver() ? pal::orchid : pal::violet.withAlpha (0.4f));
    g.drawRoundedRectangle (r, rad, 1.0f);

    const float k = (float) h * 0.09f, ax = (float) w - (float) h * 0.52f, cy = (float) h * 0.5f;
    juce::Path p;
    p.addTriangle (ax - 3 * k, cy - 1.2f * k, ax + 3 * k, cy - 1.2f * k, ax, cy + 2.2f * k);
    g.setColour (pal::orchid);
    g.fillPath (p);
}

void LeanLAF::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds ((int) (box.getHeight() * 0.4f), 1, box.getWidth() - (int) (box.getHeight() * 1.2f), box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void LeanLAF::fillTextEditorBackground (Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (pal::plum);
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, (float) h * 0.3f);
}

void LeanLAF::drawTextEditorOutline (Graphics& g, int w, int h, juce::TextEditor& t)
{
    g.setColour (t.hasKeyboardFocus (true) ? pal::orchid : pal::violet.withAlpha (0.4f));
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, (float) h * 0.3f, 1.0f);
}

void LeanLAF::drawButtonBackground (Graphics& g, juce::Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = r.getHeight() * 0.3f;
    if (b.getComponentID() == "nav")
    {
        g.setColour (over ? pal::plum2 : pal::plum);
        g.fillRoundedRectangle (r, rad);
        g.setColour (pal::violet.withAlpha (0.4f));
        g.drawRoundedRectangle (r, rad, 1.0f);
        return;
    }
    Colour a = pal::deep, c = juce::Colour (0xff9a63ff);
    if (down) { a = a.darker (0.2f); c = c.darker (0.2f); }
    else if (over) { a = a.brighter (0.12f); c = c.brighter (0.12f); }
    g.setGradientFill (juce::ColourGradient (a, r.getX(), r.getY(), c, r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
}

void LeanLAF::drawButtonText (Graphics& g, juce::TextButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    if (b.getComponentID() == "nav")
    {
        const float k = r.getHeight() * 0.16f, cx = r.getCentreX(), cy = r.getCentreY(), dir = b.getButtonText() == "<" ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath (cx - dir * k, cy - k * 1.5f);
        p.lineTo (cx + dir * k, cy);
        p.lineTo (cx - dir * k, cy + k * 1.5f);
        g.setColour (pal::orchid);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    g.setColour (juce::Colours::white);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
// Knob / ChoiceBox / PowerSwitch
//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& label, bool mini)
    : param (apvts.getParameter (id)), isMini (mini)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters (kPiF * 1.2f, kPiF * 2.8f, true);
    slider.setScrollWheelEnabled (true);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.setTooltip ("Double-click to reset");
    addAndMakeVisible (slider);

    value.setJustificationType (mini ? juce::Justification::centredLeft : juce::Justification::centred);
    value.setEditable (false, true, false);
    value.setColour (juce::Label::textColourId, pal::spark);
    value.onTextChange = [this]
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getValueForText (value.getText()));
        param->endChangeGesture();
        refresh();
    };
    addAndMakeVisible (value);

    name.setText (label, juce::dontSendNotification);
    name.setJustificationType (mini ? juce::Justification::centredLeft : juce::Justification::centred);
    name.setColour (juce::Label::textColourId, pal::haze);
    name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (name);

    slider.onValueChange = [this] { refresh(); };
    refresh();
}

void Knob::refresh()
{
    const auto t = param->getText (param->getValue(), 24);
    if (value.getText() != t && ! value.isBeingEdited()) value.setText (t, juce::dontSendNotification);
}

void Knob::resized()
{
    value.setFont (Fonts::get().semi ((isMini ? 15.0f : 14.5f) * scale));
    name.setFont (Fonts::get().reg ((isMini ? 12.5f : 12.5f) * scale));
    auto r = getLocalBounds();
    if (isMini)
    {
        const int side = std::min (r.getHeight(), (int) (r.getWidth() * 0.5f));
        slider.setBounds (r.removeFromLeft (side));
        r.removeFromLeft ((int) (4 * scale));
        name.setBounds (r.removeFromTop (r.getHeight() / 2));
        value.setBounds (r);
        return;
    }
    const int nameH = (int) (17 * scale), valH = (int) (19 * scale);
    auto text = r.removeFromBottom (nameH + valH);
    value.setBounds (text.removeFromTop (valH));
    name.setBounds (text);
    const int side = std::min (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (side, side));
}

ChoiceBox::ChoiceBox (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& label)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
        box.addItemList (c->choices, 1);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, box);
    box.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (box);
    name.setText (label, juce::dontSendNotification);
    name.setJustificationType (juce::Justification::centred);
    name.setColour (juce::Label::textColourId, pal::haze);
    name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (name);
}

void ChoiceBox::resized()
{
    auto r = getLocalBounds();
    const int h = (int) (34 * scale), nameH = (int) (17 * scale);
    auto mid = r.withSizeKeepingCentre (r.getWidth(), h + nameH + (int) (6 * scale));
    box.setBounds (mid.removeFromTop (h).reduced ((int) (4 * scale), 0));
    mid.removeFromTop ((int) (6 * scale));
    name.setBounds (mid);
}

PowerSwitch::PowerSwitch (juce::AudioProcessorValueTreeState& apvts, const juce::String& id) : param (apvts.getParameter (id))
{
    att = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { on = v > 0.5f; repaint(); });
    att->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip ("Switch this module on or off");
}

void PowerSwitch::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float h = std::min (r.getHeight(), 22.0f * scale), w = h * 1.8f;
    auto pill = Rectangle<float> (w, h).withCentre ({ r.getX() + w * 0.5f, r.getCentreY() });
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (pal::deep, pill.getX(), 0, pal::orchid, pill.getRight(), 0, false));
        g.fillRoundedRectangle (pill, h * 0.5f);
    }
    else
    {
        g.setColour (pal::plum2);
        g.fillRoundedRectangle (pill, h * 0.5f);
    }
    const float k = h - 6.0f * scale * 0.5f * 2.0f / 2.0f;
    const float tx = on ? pill.getRight() - h * 0.5f : pill.getX() + h * 0.5f;
    g.setColour (on ? pal::spark : pal::haze);
    g.fillEllipse (tx - k * 0.5f * 0.82f, pill.getCentreY() - k * 0.5f * 0.82f, k * 0.82f, k * 0.82f);

    g.setColour (on ? pal::spark : pal::haze);
    g.setFont (Fonts::get().semi (14.0f * scale));
    g.drawText (on ? "On" : "Off", Rectangle<float> (pill.getRight() + 8 * scale, r.getY(), 60 * scale, r.getHeight()), juce::Justification::centredLeft);
}

void PowerSwitch::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    param->beginChangeGesture();
    param->setValueNotifyingHost (on ? 0.0f : 1.0f);
    param->endChangeGesture();
}

//==============================================================================
// Chain strip
//==============================================================================
ChainStrip::ChainStrip (juce::AudioProcessorValueTreeState& a) : apvts (a)
{
    const auto& mods = modules();
    enabled.assign (mods.size(), true);
    for (size_t i = 0; i < mods.size(); ++i)
    {
        auto* p = apvts.getParameter (mods[i].onId);
        auto att = std::make_unique<juce::ParameterAttachment> (*p, [this, i] (float v) { enabled[i] = v > 0.5f; repaint(); });
        att->sendInitialUpdate();
        atts.push_back (std::move (att));
    }
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

Rectangle<float> ChainStrip::nodeBounds (int i) const
{
    const int n = (int) modules().size();
    const float gap = std::max (3.0f, (float) getHeight() * 0.1f);
    const float w = ((float) getWidth() - gap * (float) (n - 1)) / (float) n;
    return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
}

void ChainStrip::paint (Graphics& g)
{
    const auto& mods = modules();
    const float s = (float) getHeight() / 56.0f;
    const bool narrow = getWidth() < 640;

    // the signal line behind the nodes
    g.setColour (pal::violet.withAlpha (0.35f));
    g.fillRect (0.0f, (float) getHeight() * 0.5f - 0.5f, (float) getWidth(), 1.0f);

    for (int i = 0; i < (int) mods.size(); ++i)
    {
        auto r = nodeBounds (i);
        const bool sel = i == selected, on = enabled[(size_t) i];
        const float rad = r.getHeight() * 0.28f;

        if (sel)
        {
            g.setColour (pal::violet.withAlpha (0.28f));
            g.fillRoundedRectangle (r.expanded (2.0f * s), rad + 2.0f * s);
            g.setGradientFill (juce::ColourGradient (pal::plum2.brighter (0.15f), r.getX(), r.getY(), pal::plum, r.getRight(), r.getBottom(), false));
        }
        else
            g.setColour (on ? pal::plum : pal::voidc);
        g.fillRoundedRectangle (r, rad);
        g.setColour (sel ? pal::orchid : pal::violet.withAlpha (on ? 0.35f : 0.18f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, sel ? 1.5f : 1.0f);

        // power dot
        const float dot = 7.0f * s;
        auto d = Rectangle<float> (dot, dot).withCentre ({ r.getRight() - dot - 2 * s, r.getY() + dot + 2 * s });
        if (on) { g.setColour (pal::orchid); g.fillEllipse (d); }
        else    { g.setColour (pal::haze.withAlpha (0.6f)); g.drawEllipse (d.reduced (0.5f), 1.0f); }

        if (! narrow)
        {
            g.setColour (sel ? pal::orchid : pal::haze);
            g.setFont (Fonts::get().reg (11.5f * s));
            g.drawText (juce::String (i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (9 * s).withHeight (r.getHeight() * 0.5f).translated (0, 3 * s), juce::Justification::topLeft);
        }
        g.setColour (on ? pal::spark : pal::haze);
        g.setFont (Fonts::get().semi ((narrow ? 12.5f : 15.0f) * s));
        g.drawText (mods[(size_t) i].name, r.withTrimmedLeft (9 * s).withTrimmedRight (4 * s), narrow ? juce::Justification::centredLeft : juce::Justification::bottomLeft);
    }
}

void ChainStrip::mouseUp (const juce::MouseEvent& e)
{
    const float s = (float) getHeight() / 56.0f;
    for (int i = 0; i < (int) modules().size(); ++i)
    {
        auto r = nodeBounds (i);
        if (! r.contains (e.position)) continue;
        const float dot = 7.0f * s;
        auto hit = Rectangle<float> (dot * 2.4f, dot * 2.4f).withCentre ({ r.getRight() - dot - 2 * s, r.getY() + dot + 2 * s });
        if (hit.contains (e.position))
        {
            auto* p = apvts.getParameter (modules()[(size_t) i].onId);
            p->beginChangeGesture();
            p->setValueNotifyingHost (enabled[(size_t) i] ? 0.0f : 1.0f);
            p->endChangeGesture();
        }
        else if (onSelect)
            onSelect (i);
        return;
    }
}

//==============================================================================
// Field visualiser
//==============================================================================
FieldViz::FieldViz (LeanAudioProcessor& p) : proc (p)
{
    setOpaque (false);
    startTimerHz (30);
}

void FieldViz::timerCallback()
{
    const float li = std::sqrt (std::min (1.0f, proc.inLevel.load())), lo = std::sqrt (std::min (1.0f, proc.outLevel.load()));
    inLvl  += (li - inLvl) * 0.35f;
    outLvl += (lo - outLvl) * 0.35f;
    energy += (outLvl - energy) * 0.08f;
    phase += 0.045f + 0.1f * energy;

    // spectrum of the last 2048 output samples
    const int end = proc.scopePos.load (std::memory_order_acquire);
    for (int i = 0; i < 2048; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (2.0f * kPiF * (float) i / 2047.0f);
        fftData[(size_t) i] = proc.scope[(size_t) ((end - 2048 + i) & 4095)] * w;
    }
    std::fill (fftData.begin() + 2048, fftData.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const float sr = (float) proc.currentSampleRate, binHz = sr / 2048.0f;
    for (int b = 0; b < numBands; ++b)
    {
        const float f0 = 30.0f * std::pow (16000.0f / 30.0f, (float) b / numBands);
        const float f1 = 30.0f * std::pow (16000.0f / 30.0f, (float) (b + 1) / numBands);
        const int i0 = std::max (1, (int) (f0 / binHz)), i1 = std::max (i0 + 1, std::min (1023, (int) (f1 / binHz) + 1));
        float m = 0;
        for (int i = i0; i < i1; ++i) m = std::max (m, fftData[(size_t) i]);
        const float db = 20.0f * std::log10 (std::max (m / 512.0f, 1.0e-6f));
        const float v = juce::jlimit (0.0f, 1.0f, (db + 78.0f) / 66.0f);
        bands[(size_t) b] = v > bands[(size_t) b] ? v : bands[(size_t) b] * 0.88f + v * 0.12f;
    }
    repaint();
}

void FieldViz::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float s = juce::jlimit (0.6f, 2.5f, b.getHeight() / 260.0f);
    const float ts = std::max (1.0f, b.getHeight() / 230.0f);   // text never gets tiny
    const float R = 16.0f * s;

    juce::Path frame;
    frame.addRoundedRectangle (b, R);
    g.setGradientFill (juce::ColourGradient (pal::plum.darker (0.5f), b.getX(), b.getY(), pal::voidc, b.getRight(), b.getBottom(), false));
    g.fillPath (frame);

    g.saveState();
    g.reduceClipRegion (frame, {});

    const float cy = b.getCentreY() - b.getHeight() * 0.04f, H = b.getHeight() * 0.36f;
    const float x0 = b.getX() + b.getWidth() * 0.09f, x1 = b.getRight() - b.getWidth() * 0.09f;

    // glow in the middle that breathes with the level
    g.setGradientFill (juce::ColourGradient (pal::violet.withAlpha (0.10f + 0.22f * energy), b.getCentreX(), cy,
                                             Colour (0x00000000), b.getCentreX() + b.getWidth() * 0.5f, cy, true));
    g.fillRect (b);

    // spectrum, quiet, underneath everything
    {
        const float bw = b.getWidth() / (float) numBands;
        for (int i = 0; i < numBands; ++i)
        {
            const float v = bands[(size_t) i], bh = v * b.getHeight() * 0.34f;
            g.setGradientFill (juce::ColourGradient (pal::violet.withAlpha (0.38f * (0.35f + v)), 0, b.getBottom() - bh, pal::violet.withAlpha (0.0f), 0, b.getBottom(), false));
            g.fillRect (b.getX() + (float) i * bw + bw * 0.18f, b.getBottom() - bh, bw * 0.64f, bh);
        }
    }

    // field lines
    const int N = 21;
    for (int k = 0; k < N; ++k)
    {
        const float kk = (float) k / (float) (N - 1) * 2.0f - 1.0f, mid = 1.0f - std::abs (kk);
        juce::Path p;
        const int steps = 72;
        for (int j = 0; j <= steps; ++j)
        {
            const float u = (float) j / (float) steps, env = std::sin (kPiF * u);
            const float wob = (0.014f + 0.17f * outLvl) * H * env
                              * std::sin (u * (5.0f + (float) (k % 5) * 1.7f) * 2.0f * kPiF - phase * (0.9f + 0.12f * (float) (k % 4)) + (float) k * 0.7f);
            const float y = cy + kk * H * std::pow (env, 0.85f) + wob;
            const float x = x0 + (x1 - x0) * u;
            if (j == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        const auto col = pal::violet.interpolatedWith (pal::orchid, mid);
        const float a = 0.10f + 0.6f * std::pow (mid, 1.5f) * (0.55f + 0.45f * energy * 2.0f);
        g.setColour (col.withAlpha (juce::jlimit (0.0f, 1.0f, a * 0.28f)));
        g.strokePath (p, juce::PathStrokeType (5.0f * s));
        g.setColour (col.withAlpha (juce::jlimit (0.0f, 1.0f, a)));
        g.strokePath (p, juce::PathStrokeType (1.1f * s));
    }

    // poles
    auto pole = [&] (float x, float level)
    {
        const float r = (9.0f + 16.0f * level) * s;
        g.setGradientFill (juce::ColourGradient (pal::orchid.withAlpha (0.85f), x, cy, Colour (0x00000000), x + r * 2.2f, cy, true));
        g.fillEllipse (x - r * 2.2f, cy - r * 2.2f, r * 4.4f, r * 4.4f);
        g.setColour (pal::spark);
        g.fillEllipse (x - 4.0f * s, cy - 4.0f * s, 8.0f * s, 8.0f * s);
    };
    pole (x0, inLvl);
    pole (x1, outLvl);

    g.setColour (pal::haze);
    g.setFont (Fonts::get().reg (14.0f * ts));
    g.drawText ("In", Rectangle<float> (x0 - 30 * ts, cy + 28 * s, 60 * ts, 18 * ts), juce::Justification::centred);
    g.drawText ("Out", Rectangle<float> (x1 - 30 * ts, cy + 28 * s, 60 * ts, 18 * ts), juce::Justification::centred);

    // pitch readout while Tune is working
    const float det = proc.detectedMidi.load(), tgt = proc.targetMidi.load();
    if (det >= 0.0f && tgt >= 0.0f)
    {
        g.setColour (pal::spark);
        g.setFont (Fonts::get().semi (17.0f * ts));
        g.drawText (noteName (det) + "  to  " + noteName (tgt), Rectangle<float> (b.getX() + 16 * ts, b.getY() + 10 * ts, 220 * ts, 24 * ts), juce::Justification::centredLeft);
    }
    g.restoreState();

    g.setColour (pal::violet.withAlpha (0.3f));
    g.drawRoundedRectangle (b.reduced (0.5f), R, 1.0f);
}

//==============================================================================
// Editor
//==============================================================================
LeanEditor::LeanEditor (LeanAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), viz (p), strip (p.apvts),
      mixKnob (p.apvts, "mix", "Mix", true), outKnob (p.apvts, "out", "Output", true)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (viz);
    addAndMakeVisible (strip);
    strip.onSelect = [this] (int i) { selectModule (i); };

    const auto& mods = modules();
    for (size_t mi = 0; mi < mods.size(); ++mi)
    {
        power[mi] = std::make_unique<PowerSwitch> (p.apvts, mods[mi].onId);
        addChildComponent (*power[mi]);
        for (auto& c : mods[mi].ctls)
        {
            Item it { (int) mi, c.combo, nullptr, nullptr };
            if (c.combo) { it.choice = std::make_unique<ChoiceBox> (p.apvts, c.id, c.label); addChildComponent (*it.choice); }
            else         { it.knob = std::make_unique<Knob> (p.apvts, c.id, c.label); addChildComponent (*it.knob); }
            items.push_back (std::move (it));
        }
    }
    addAndMakeVisible (mixKnob);
    addAndMakeVisible (outKnob);

    for (int i = 0; i < presetCount(); ++i) presetBox.addItem (presetName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    for (auto* b : { &prevBtn, &nextBtn })
    {
        b->setComponentID ("nav");
        addAndMakeVisible (*b);
    }
    prevBtn.setButtonText ("<");
    nextBtn.setButtonText (">");
    prevBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + presetCount() - 1) % presetCount()); };
    nextBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % presetCount()); };

    prompt.setMultiLine (false);
    prompt.setReturnKeyStartsNewLine (false);
    prompt.setTextToShowWhenEmpty ("Describe the sound: dark, wide, hard tune, more space...", pal::haze);
    prompt.setColour (juce::TextEditor::backgroundColourId, pal::plum);
    prompt.onReturnKey = [this] { runPrompt(); };
    addAndMakeVisible (prompt);

    buildBtn.setButtonText ("Build");
    buildBtn.onClick = [this] { runPrompt(); };
    addAndMakeVisible (buildBtn);

    feedback.setColour (juce::Label::textColourId, pal::haze);
    feedback.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (feedback);

    setResizeLimits (850, 560, 1900, 1200);
    setResizable (true, true);
    setSize (1000, 660);
    selectModule (0);
    startTimerHz (12);
}

LeanEditor::~LeanEditor() { setLookAndFeel (nullptr); }

void LeanEditor::runPrompt()
{
    const auto text = prompt.getText().trim();
    if (text.isEmpty()) return;
    const auto done = applyPrompt (proc.apvts, text);
    feedback.setText (done.isEmpty() ? "Nothing matched. Try: dark, bright, wide, wet, dry, echo, hard tune, natural, gritty, clean, loud, F# minor."
                                     : "Built: " + done, juce::dontSendNotification);
    if (done.isNotEmpty()) prompt.clear();
}

void LeanEditor::selectModule (int i)
{
    selected = i;
    strip.setSelected (i);
    for (size_t m = 0; m < 10; ++m) power[m]->setVisible ((int) m == i);
    for (auto& it : items)
    {
        const bool vis = it.module == i;
        if (it.knob) it.knob->setVisible (vis);
        if (it.choice) it.choice->setVisible (vis);
    }
    resized();
    repaint();
}

void LeanEditor::timerCallback()
{
    for (auto& it : items) if (it.knob && it.module == selected) it.knob->refresh();
    mixKnob.refresh(); outKnob.refresh();
    const int prog = proc.getCurrentProgram();
    if (prog != lastProgram) { lastProgram = prog; presetBox.setSelectedId (prog + 1, juce::dontSendNotification); }
}

void LeanEditor::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (pal::voidc, 0, 0, pal::plum.darker (0.55f), 0, b.getBottom(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (pal::violet.withAlpha (0.20f), b.getWidth() * 0.12f, b.getHeight() * 0.05f, Colour (0x00000000), b.getWidth() * 0.12f + b.getWidth() * 0.55f, b.getHeight() * 0.05f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (pal::deep.withAlpha (0.16f), b.getWidth() * 0.95f, b.getHeight() * 0.98f, Colour (0x00000000), b.getWidth() * 0.95f - b.getWidth() * 0.5f, b.getHeight() * 0.98f, true));
    g.fillRect (b);

    // logo
    auto logo = headerR.toFloat();
    g.setGradientFill (juce::ColourGradient (pal::spark, logo.getX(), logo.getY(), pal::orchid, logo.getX() + 150 * s, logo.getBottom(), false));
    g.setFont (Fonts::get().disp (30.0f * s).withExtraKerningFactor (0.1f));
    g.drawText ("LEAN", logo.withWidth (200 * s).withTrimmedBottom (14 * s), juce::Justification::centredLeft);
    g.setColour (pal::haze);
    g.setFont (Fonts::get().reg (13.0f * s));
    if (getWidth() > 760)
        g.drawText ("Trap vocal chain", logo.withWidth (200 * s).withTrimmedTop (38 * s), juce::Justification::centredLeft);

    // module title
    const auto& m = modules()[(size_t) selected];
    auto ph = panelHeadR.toFloat();
    g.setColour (pal::spark);
    g.setFont (Fonts::get().disp (19.0f * s).withExtraKerningFactor (0.06f));
    const float tw = juce::GlyphArrangement::getStringWidth (Fonts::get().disp (19.0f * s).withExtraKerningFactor (0.06f), m.name);
    g.drawText (m.name, ph.withWidth (tw + 4), juce::Justification::centredLeft);
    g.setColour (pal::haze);
    g.setFont (Fonts::get().reg (14.5f * s));
    g.drawText (m.blurb, ph.withTrimmedLeft (tw + 22 * s).withTrimmedRight (110 * s), juce::Justification::centredLeft, true);
}

void LeanEditor::resized()
{
    s = juce::jlimit (0.85f, 2.2f, std::min ((float) getWidth() / 1000.0f, (float) getHeight() / 660.0f));
    const bool compact = getWidth() < 820;
    auto r = getLocalBounds().reduced ((int) (22 * s), (int) (16 * s));

    // header
    headerR = r.removeFromTop ((int) (60 * s));
    {
        auto h = headerR;
        auto right = h.removeFromRight ((int) (compact ? 230 * s : 300 * s));
        const int knobW = right.getWidth() / 2;
        mixKnob.setScale (s); outKnob.setScale (s);
        mixKnob.setBounds (right.removeFromLeft (knobW).reduced ((int) (4 * s), (int) (8 * s)));
        outKnob.setBounds (right.reduced ((int) (4 * s), (int) (8 * s)));

        const int navW = (int) (compact ? 280 * s : 360 * s), bh = (int) (36 * s);
        auto nav = Rectangle<int> (navW, bh).withCentre ({ getWidth() / 2 - (int) (30 * s), h.getCentreY() });
        if (nav.getX() < h.getX() + (int) (180 * s)) nav.setX (h.getX() + (int) (180 * s));
        prevBtn.setBounds (nav.removeFromLeft (bh));
        nextBtn.setBounds (nav.removeFromRight (bh));
        presetBox.setBounds (nav.reduced ((int) (6 * s), 0));
    }
    r.removeFromTop ((int) (8 * s));

    strip.setBounds (r.removeFromTop ((int) (56 * s)));
    r.removeFromTop ((int) (12 * s));

    // footer
    auto footer = r.removeFromBottom ((int) (68 * s));
    feedback.setFont (Fonts::get().reg (13.5f * s));
    feedback.setBounds (footer.removeFromTop ((int) (22 * s)));
    auto line = footer.removeFromBottom ((int) (40 * s));
    buildBtn.setBounds (line.removeFromRight ((int) (110 * s)));
    line.removeFromRight ((int) (10 * s));
    prompt.setBounds (line);
    prompt.setFont (Fonts::get().reg (16.0f * s));
    prompt.setIndents ((int) (16 * s), (int) (9 * s));
    r.removeFromBottom ((int) (8 * s));

    // visualiser + module panel
    const int vizH = (int) ((float) r.getHeight() * 0.50f);
    viz.setBounds (r.removeFromTop (vizH));
    r.removeFromTop ((int) (12 * s));

    panelHeadR = r.removeFromTop ((int) (40 * s));
    {
        auto pr = panelHeadR.removeFromRight ((int) (100 * s));
        power[(size_t) selected]->setScale (s);
        power[(size_t) selected]->setBounds (pr);
    }
    for (size_t m = 0; m < 10; ++m) if ((int) m != selected) power[m]->setBounds ({});

    std::vector<Item*> mine;
    float total = 0;
    for (auto& it : items) if (it.module == selected) { mine.push_back (&it); total += it.combo ? 1.5f : 1.0f; }
    const float unit = std::min ((float) r.getWidth() / std::max (total, 1.0f), 170.0f * s);
    float x = (float) r.getX() + ((float) r.getWidth() - unit * total) * 0.5f;
    for (auto* it : mine)
    {
        const float w = unit * (it->combo ? 1.5f : 1.0f);
        Rectangle<int> cell ((int) x, r.getY(), (int) w, r.getHeight());
        if (it->knob)   { it->knob->setScale (s); it->knob->setBounds (cell.reduced ((int) (6 * s), 0).withHeight (std::min (cell.getHeight(), (int) (190 * s)))); }
        if (it->choice) { it->choice->setScale (s); it->choice->setBounds (cell.withHeight (std::min (cell.getHeight(), (int) (110 * s)))); }
        x += w;
    }
}
}
