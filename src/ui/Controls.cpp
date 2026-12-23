#include "Controls.h"

namespace gsc
{
using namespace juce;

ParamKnob::ParamKnob (const ParamInfo& p, Binding b, Colour inkColour, Colour cap) : info (p), bind (std::move (b)), ink (inkColour)
{
    setTitle (u8 (p.name));
    dial.setSliderStyle (Slider::RotaryHorizontalVerticalDrag); dial.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    dial.setRotaryParameters (-2.36f, 2.36f, true); dial.setMouseDragSensitivity (190); dial.setTitle (u8 (p.name)); dial.setWantsKeyboardFocus (true);
    dial.setRange (p.min, p.max, 0.0); if (p.centre > 0) dial.setSkewFactorFromMidPoint (p.centre);
    dial.setDoubleClickReturnValue (true, p.def); dial.setScrollWheelEnabled (true);
    dial.textFromValueFunction = [this] (double v) { return formatValue (info, (float) v); };
    dial.setColour (Slider::thumbColourId, cap); dial.setColour (Slider::rotarySliderOutlineColourId, colours::ivory); dial.setColour (Slider::rotarySliderFillColourId, colours::lamp);
    dial.setValue (bind.get(), dontSendNotification);
    dial.onValueChange = [this] { bind.set ((float) dial.getValue()); value.setText (formatValue (info, (float) dial.getValue()), dontSendNotification); };
    dial.onMenu = [this] { if (bind.menu) bind.menu (dial); };
    addAndMakeVisible (dial);
    value.setText (formatValue (info, bind.get()), dontSendNotification); value.setJustificationType (Justification::centred); value.setFont (label (14.5f)); value.setEditable (false, true, false);
    value.setColour (Label::textColourId, ink); value.setColour (Label::textWhenEditingColourId, colours::ivory); value.setColour (Label::backgroundWhenEditingColourId, colours::deck); value.setBorderSize ({ 0, 0, 0, 0 });
    value.setTooltip (u8 ("Doble clic para escribir el valor")); value.setMinimumHorizontalScale (0.7f);
    value.onTextChange = [this] { const auto v = std::clamp ((float) parseValue (info, value.getText()), info.min, info.max); bind.set (v); dial.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification); };
    addAndMakeVisible (value);
}
void ParamKnob::resized()
{
    auto r = getLocalBounds(); value.setBounds (r.removeFromBottom (18)); r.removeFromTop (19);
    const int d = std::min (r.getWidth(), r.getHeight()); dial.setBounds (r.withSizeKeepingCentre (d, d));
}
void ParamKnob::paint (Graphics& g)
{
    g.setColour (ink); g.setFont (label (14.0f, true)); g.drawFittedText (u8 (info.name), getLocalBounds().removeFromTop (18), Justification::centred, 1, 0.7f);
    if (shownCc >= 0) { g.setColour (ink.withAlpha (0.75f)); g.setFont (label (11.0f)); g.drawText ("CC " + String (shownCc), dial.getBounds().withTop (dial.getBottom() - 13), Justification::centred); }
}
void ParamKnob::poll()
{
    const int cc = bind.cc ? bind.cc() : -1; if (cc != shownCc) { shownCc = cc; repaint(); }
    if (bind.ruled)
        if (const auto rule = bind.ruled(); rule != shownRule)
        {
            shownRule = rule; const bool free = rule.isEmpty(); dial.setEnabled (free); dial.setAlpha (free ? 1.0f : 0.45f); value.setEditable (false, free, false);
            value.setText (free ? formatValue (info, bind.get()) : rule, dontSendNotification);
        }
    if (dial.isMouseButtonDown() || value.isBeingEdited() || shownRule.isNotEmpty()) return;
    const float v = bind.get(); if (std::abs ((float) dial.getValue() - v) < 1.0e-5f) return;
    dial.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification);
}

ChoiceRow::ChoiceRow (const ParamInfo& p, Binding b, Colour c) : info (p), bind (std::move (b)), ink (c)
{
    setTitle (u8 (p.name));
    for (size_t i = 0; i < p.choices.size(); ++i)
    {
        auto* n = buttons.add (new BarButton (u8 (p.choices[i]))); n->size = 13.5f; n->setTooltip (u8 (p.name) + ": " + u8 (p.choices[i]));
        n->onClick = [this, i] { bind.set ((float) i); poll(); }; addAndMakeVisible (n);
    }
    poll();
}
int ChoiceRow::naturalWidth() const { int w = 0; for (auto* b : buttons) w += std::max (40, GlyphArrangement::getStringWidthInt (text (13.5f, true), b->getButtonText()) + 22) + 3; return w; }
void ChoiceRow::resized()
{
    auto r = getLocalBounds().withTrimmedTop (19); const float scale = std::min (1.0f, (float) r.getWidth() / (float) naturalWidth());
    for (auto* b : buttons) { b->setBounds (r.removeFromLeft ((int) (scale * (float) std::max (40, GlyphArrangement::getStringWidthInt (text (13.5f, true), b->getButtonText()) + 22)))); r.removeFromLeft (3); }
}
void ChoiceRow::paint (Graphics& g) { g.setColour (ink); g.setFont (label (14.0f, true)); g.drawText (u8 (info.name), getLocalBounds().removeFromTop (18), Justification::centredLeft); }
void ChoiceRow::poll() { const int v = roundToInt (bind.get()); if (v == shown) return; shown = v; for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == v, dontSendNotification); }

Switch::Switch (const String& name, Binding b, Colour c) : Button (name), bind (std::move (b)), ink (c)
{ setTitle (name); setClickingTogglesState (true); setToggleState (bind.get() > 0.5f, dontSendNotification); onClick = [this] { bind.set (getToggleState() ? 1.0f : 0.0f); }; }
int Switch::naturalWidth() const { return 44 + GlyphArrangement::getStringWidthInt (label (14.0f, true), getName()) + 8; }
void Switch::paintButton (Graphics& g, bool over, bool)
{
    const bool on = getToggleState(); auto r = getLocalBounds().toFloat(); const auto track = r.removeFromLeft (36).withSizeKeepingCentre (34, 18);
    g.setColour (on ? colours::lamp : Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (track, 9);
    g.setColour (on ? colours::deck : colours::ivory.withAlpha (over ? 1.0f : 0.8f)); g.fillEllipse (Rectangle<float> (13, 13).withCentre ({ on ? track.getRight() - 9 : track.getX() + 9, track.getCentreY() }));
    if (hasKeyboardFocus (true)) { g.setColour (colours::ivory); g.drawRoundedRectangle (track.expanded (2), 11, 1.2f); }
    g.setColour (ink); g.setFont (label (14.0f, true)); g.drawFittedText (getName(), r.withTrimmedLeft (8).toNearestInt(), Justification::centredLeft, 1, 0.8f);
}
void Switch::poll() { const bool v = bind.get() > 0.5f; if (v != getToggleState()) setToggleState (v, dontSendNotification); }

void Meter::set (float peak, bool clip)
{
    const float v = clamp01 ((gainToDb (peak) + 60.0f) / 60.0f); const float next = v > level ? v : level * 0.86f + v * 0.14f;
    const float oldHeld = held; const int oldClip = clipped;
    if (v >= held) { held = v; hold = 28; } else if (--hold < 0) held = std::max (0.0f, held - 0.02f);
    clipped = clip ? 45 : std::max (0, clipped - 1);
    if (std::abs (next - level) > 0.002f || held != oldHeld || (clipped > 0) != (oldClip > 0)) { level = next; repaint(); }
}
void Meter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat(); const int n = std::max (8, (int) ((horizontal ? r.getWidth() : r.getHeight()) / 5)); const float s = (horizontal ? r.getWidth() : r.getHeight()) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float t = ((float) i + 0.5f) / (float) n; const auto c = t > 0.95f ? colours::danger : t > 0.8f ? colours::lamp : colours::good;
        const bool lit = t <= level || std::abs (t - held) < 0.5f / (float) n || (i == n - 1 && clipped > 0);
        g.setColour (lit ? c : c.withAlpha (0.13f));
        g.fillRect (horizontal ? Rectangle<float> (r.getX() + s * (float) i, r.getY(), s - 1.5f, r.getHeight()) : Rectangle<float> (r.getX(), r.getBottom() - s * (float) (i + 1), r.getWidth(), s - 1.5f));
    }
}
} // namespace gsc
