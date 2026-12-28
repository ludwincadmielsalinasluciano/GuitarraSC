#include "Controls.h"

namespace gsc
{
using namespace juce;

ParamKnob::ParamKnob (const ParamInfo& p, Binding b, Colour tint, bool vertical) : fader (vertical), info (p), bind (std::move (b))
{
    setTitle (u8 (p.name)); dial.tint = tint; dial.fader = fader;
    dial.setSliderStyle (fader ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag); dial.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    dial.setRotaryParameters (-2.36f, 2.36f, true); dial.setMouseDragSensitivity (190); dial.setTitle (u8 (p.name)); dial.setWantsKeyboardFocus (true);
    dial.setRange (p.min, p.max, 0.0); if (p.centre > 0) dial.setSkewFactorFromMidPoint (p.centre);
    dial.setDoubleClickReturnValue (true, p.def); dial.setScrollWheelEnabled (true);
    dial.textFromValueFunction = [this] (double v) { return formatValue (info, (float) v); };
    dial.setValue (bind.get(), dontSendNotification);
    dial.onValueChange = [this] { bind.set ((float) dial.getValue()); value.setText (formatValue (info, (float) dial.getValue()), dontSendNotification); };
    dial.onMenu = [this] { if (bind.menu) bind.menu (dial); };
    addAndMakeVisible (dial);
    value.setText (formatValue (info, bind.get()), dontSendNotification); value.setJustificationType (Justification::centred); value.setFont (text (15.0f, true)); value.setEditable (false, true, false);
    value.setColour (Label::textWhenEditingColourId, colours::ivory); value.setColour (Label::backgroundWhenEditingColourId, colours::deck); value.setBorderSize ({ 0, 0, 0, 0 });
    value.setTooltip (u8 ("Doble clic para escribir el valor")); value.setMinimumHorizontalScale (0.7f);
    value.onTextChange = [this] { const auto v = std::clamp ((float) parseValue (info, value.getText()), info.min, info.max); bind.set (v); dial.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification); };
    addAndMakeVisible (value);
}
// Deslizador de ecualizador: el color sale del cero hacia donde esté la banda, así la fila entera dibuja la curva.
void ParamKnob::Dial::paintFader (Graphics& g)
{
    const float x = (float) getWidth() * 0.5f, top = (float) getPositionOfValue (getMaximum()), bottom = (float) getPositionOfValue (getMinimum()), y = (float) getPositionOfValue (getValue()), zero = getMinimum() < 0 && getMaximum() > 0 ? (float) getPositionOfValue (0.0) : bottom; const auto rail = Rectangle<float> (6, bottom - top + 6).withPosition (x - 3, top - 3);
    g.setColour (colours::line.withAlpha (0.55f)); for (int i = 0; i <= 8; ++i) { const float at = top + (bottom - top) * (float) i / 8, w = i % 4 == 0 ? 9.0f : 5.0f; g.fillRect (x - 9 - w, at - 0.5f, w, 1.0f); g.fillRect (x + 9, at - 0.5f, w, 1.0f); }
    g.setColour (stage::meterBlack); g.fillRoundedRectangle (rail, 3); g.setColour (colours::line); g.drawRoundedRectangle (rail, 3, 1);
    const auto lit = Rectangle<float> (4, std::abs (zero - y)).withPosition (x - 2, std::min (zero, y)); if (lit.getHeight() > 1) { g.setColour (tint.withAlpha (0.18f)); g.fillRoundedRectangle (lit.expanded (4, 0), 4); g.setColour (tint); g.fillRoundedRectangle (lit, 2); }
    const auto cap = Rectangle<float> (std::min (34.0f, (float) getWidth() - 6), 18).withCentre ({ x, y }); g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (cap.translated (0, 2), 5); stage::body (g, cap, 5, isMouseOverOrDragging() ? stage::controlHover.brighter (0.12f) : stage::controlHover, false, stage::mix (colours::line, tint, 0.5f), 1.0f);
    g.setColour (stage::mix (tint, Colours::white, 0.35f)); g.fillRoundedRectangle (cap.withSizeKeepingCentre (cap.getWidth() - 12, 2.4f), 1.2f); if (showsFocus (*this)) { g.setColour (Colours::white); g.drawRoundedRectangle (cap.expanded (2), 7, 1.2f); }
}
void ParamKnob::Dial::paint (Graphics& g)
{
    if (fader) { paintFader (g); return; }
    const auto r = getLocalBounds().toFloat().reduced (1); const auto t = [this] (double v) { return (float) valueToProportionOfLength (v); };
    drawDial (g, r, t (getValue()), getMinimum() < 0 && getMaximum() > 0 ? t (0.0) : 0.0f, tint, isEnabled());
    if (showsFocus (*this)) { g.setColour (colours::ivory.withAlpha (0.7f)); g.drawEllipse (r.reduced (r.getWidth() * 0.19f), 1.2f); }
}
void ParamKnob::resized()
{
    if (fader) { auto r = getLocalBounds().reduced (1, 2); r.removeFromTop (20); value.setBounds (r.removeFromBottom (22)); dial.setBounds (r.withSizeKeepingCentre (std::min (r.getWidth(), 56), r.getHeight())); return; }
    const int d = std::min ({ dialSize, getWidth(), getHeight() - extra }); auto r = getLocalBounds().withSizeKeepingCentre (getWidth(), d + extra);
    r.removeFromTop (20); dial.setBounds (r.removeFromTop (d).withSizeKeepingCentre (d, d)); value.setBounds (r.removeFromBottom (22));
}
void ParamKnob::paint (Graphics& g)
{
    g.setColour (colours::dim); g.setFont (fader ? text (13, true) : caps (11.0f)); g.drawFittedText (fader ? u8 (info.name) : upper (u8 (info.name)), Rectangle<int> (1, dial.getY() - 20, getWidth() - 2, 16), Justification::centred, 1, 0.66f);
    if (shownCc >= 0) { g.setColour (colours::accent); g.setFont (text (11.0f, true)); g.drawText (Rig::midiName (shownCc), dial.getBounds().withTop (dial.getBottom() - 13), Justification::centred); }
}
void ParamKnob::poll()
{
    const int cc = bind.cc ? bind.cc() : -1; if (cc != shownCc) { shownCc = cc; repaint(); }
    if (bind.ruled)
        if (const auto rule = bind.ruled(); rule != shownRule)
        {
            shownRule = rule; const bool free = rule.isEmpty(); dial.setEnabled (free); value.setEditable (false, free, false); value.setColour (Label::textColourId, free ? colours::ivory : colours::dim);
            value.setText (free ? formatValue (info, bind.get()) : rule, dontSendNotification);
        }
    if (dial.isMouseButtonDown() || value.isBeingEdited() || shownRule.isNotEmpty()) return;
    const float v = bind.get(); if (std::abs ((float) dial.getValue() - v) < 1.0e-5f) return;
    dial.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification);
}

void Field::paint (Graphics& g) { g.setColour (colours::dim); g.setFont (caps (11.0f)); g.drawFittedText (upper (name), getLocalBounds().removeFromTop (15), Justification::centred, 1, 0.66f); }

Stepper::Stepper (const ParamInfo& p, Binding b) : Field (u8 (p.name), std::move (b)), info (p)
{
    less.size = more.size = 13; value.size = 13.5f; value.setTitle (u8 (p.name)); for (auto* c : { &less, &value, &more }) addAndMakeVisible (c);
    less.onClick = [this] { move (-1); }; more.onClick = [this] { move (1); };
    value.onClick = [this]
    {
        if (onList) { onList (value); return; }
        PopupMenu m; for (int i = 0; i < (int) info.choices.size(); ++i) m.addItem (u8 (info.choices[(size_t) i]), true, i == shown, [safe = SafePointer<Stepper> (this), i] { if (safe) { safe->bind.set ((float) i); safe->poll(); } });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (value));
    };
    poll();
}
void Stepper::move (int d) { const int n = (int) info.choices.size(); bind.set ((float) ((roundToInt (bind.get()) + d + n) % n)); poll(); }
void Stepper::resized() { auto r = body(); less.setBounds (r.removeFromLeft (26)); more.setBounds (r.removeFromRight (26)); value.setBounds (r.reduced (3, 0)); }
void Stepper::poll() { const int v = std::clamp (roundToInt (bind.get()), 0, (int) info.choices.size() - 1); if (v == shown) return; shown = v; value.setButtonText (u8 (info.choices[(size_t) v])); }

Switch::Switch (const String& n, Binding b, Colour tint) : Field (n, std::move (b))
{ button.lit = tint; button.size = 13.5f; button.setTitle (n); addAndMakeVisible (button); button.onClick = [this] { bind.set (button.getToggleState() ? 0.0f : 1.0f); poll(); }; poll(); }
void Switch::poll() { const bool v = bind.get() > 0.5f; if (v == button.getToggleState() && button.getButtonText().isNotEmpty()) return; button.setToggleState (v, dontSendNotification); button.setButtonText (v ? u8 ("Sí") : String ("No")); }

void Meter::set (float peak, bool clip)
{
    const float v = clamp01 ((gainToDb (peak) + 60.0f) / 60.0f); const float next = v > level ? v : level * 0.86f + v * 0.14f;
    const int oldClip = clipped;
    if (v >= held) { held = v; hold = 28; } else if (--hold < 0) held = std::max (0.0f, held - 0.02f);
    clipped = clip ? 45 : std::max (0, clipped - 1);
    const int length = std::max (1, horizontal ? getWidth() : getHeight()), led = (roundToInt (next * (float) length / 4) << 12) + roundToInt (held * (float) length); level = next;
    if (led != drawn || (clipped > 0) != (oldClip > 0)) { drawn = led; repaint(); }      // solo si cambia alguna luz
}
void Meter::paint (Graphics& g)
{
    leds.paint (g, getLocalBounds().toFloat(), horizontal, clipped > 0 ? 1.0f : level, held);      // al saturar se enciende hasta el rojo
}

const std::vector<std::pair<Colour, bool>>& presetLights (const PresetEntry& e)
{
    static std::map<String, std::vector<std::pair<Colour, bool>>> known; const auto key = e.isFactory() ? "*" + e.name : e.file.getFullPathName() + String (e.file.getLastModificationTime().toMilliseconds()); if (const auto it = known.find (key); it != known.end()) return it->second;
    auto& out = known[key]; const auto json = JSON::parse (e.isFactory() ? e.factoryJson : e.file.getSize() < 4000000 ? e.file.loadFileAsString() : String());
    if (const auto* blocks = json["bloques"].getArray()) for (auto& b : *blocks) if (const auto* t = findBlockType (b["tipo"].toString().toStdString()); t != nullptr && t->role == Role::normal && out.size() < kMaxBlocks)
    {
        const auto* scenes = b["escenas"].getArray(); const auto& values = scenes != nullptr && ! scenes->isEmpty() ? (*scenes)[jlimit (0, scenes->size() - 1, (int) json["escena"])]["valores"] : b["valores"]; const int p = t->modelParam();
        out.push_back ({ glow (*t, t->model (p < 0 ? 0 : (int) values.getProperty (Identifier (t->modelId), t->params[(size_t) p].def))), true });
    }
    return out;
}
} // namespace gsc
