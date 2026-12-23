#include "Board.h"

namespace gsc
{
using namespace juce;

// ------------------------------------------------------------------------------------------- Pulsadores
Board::Board (Rig& r, bool large) : rig (r), big (large) { setTitle ("Pedalera"); setDescription (u8 ("Teclas 1 a 8 para pisar y M para cambiar de modo")); }

Board::Pad Board::describe (int i) const
{
    Pad p;
    if (rig.footMode() == FootMode::scenes) { p.on = i == rig.scene(); p.used = rig.sceneUsed (i); p.tag = Rig::sceneTag (i); p.name = rig.sceneName (i); p.colour = sceneColour (i); if (p.name.isEmpty()) p.name = p.used ? "Escena " + p.tag : u8 ("Vacía"); }
    else if (rig.footMode() == FootMode::presets)
    {
        const int k = rig.presetOnFoot (i); p.used = k >= 0; p.on = p.used && k == rig.currentIndex(); p.colour = modeColour (FootMode::presets);
        if (p.used) { p.tag = presetCode (k); p.name = rig.presets()[(size_t) k].name; p.note = rig.presets()[(size_t) k].group; } else p.name = u8 ("Vacío");
    }
    else
    {
        p.tag = String (i + 1); const auto* s = rig.onFoot (i); p.used = s != nullptr; p.colour = s != nullptr ? glow (*s->type) : colours::faint; p.name = s == nullptr ? String ("Sin asignar") : s->type->role == Role::join ? String ("Camino B") : u8 (s->type->name);
        if (s != nullptr) { p.on = s->block->engaged(); if (s->block->file.loaded) p.note = u8 (s->block->file.title); }
    }
    return p;
}
void Board::poll()
{
    std::vector<float> now { rig.bpm() }; for (auto& s : rig.slots()) now.push_back (s.block->engaged() ? 1.0f : 0.0f);
    if (now != seen) { seen = std::move (now); repaint(); }
}
void Board::resized()
{
    auto r = getLocalBounds().toFloat(); const float gap = big ? 12.0f : 9.0f, side = std::clamp (r.getWidth() * 0.155f, 128.0f, 230.0f), h = (r.getHeight() - gap) * 0.5f; auto column = r.removeFromRight (side); r.removeFromRight (gap); const float w = (r.getWidth() - gap * 3) / 4;
    for (int i = 0; i < kFeet; ++i) pads[(size_t) i] = { r.getX() + (w + gap) * (float) (i % 4), r.getY() + (h + gap) * (float) (i / 4), w, h };
    pads[modePad] = column.removeFromTop (h); pads[tapPad] = column.removeFromBottom (h);
}
void Board::paint (Graphics& g)
{
    const float high = pads[0].getHeight(), tag = big ? std::clamp (high * 0.12f, 20.0f, 34.0f) : std::clamp (high * 0.13f, 16.0f, 24.0f), name = big ? std::clamp (high * 0.135f, 22.0f, 40.0f) : std::clamp (high * 0.145f, 17.0f, 27.0f);
    for (int i = 0; i < kFeet; ++i)
    {
        const auto p = describe (i); auto r = pads[(size_t) i].reduced (2); const bool lift = i == hover;
        if (p.on) halo (g, r, 11, p.colour, big ? 12.0f : 8.0f);
        auto fill = p.on ? colours::deck.interpolatedWith (p.colour, 0.34f) : p.used ? Colour (0xff131319) : Colour (0xff0c0c11); if (i == held) fill = fill.darker (0.25f); else if (lift) fill = fill.brighter (0.05f);
        g.setColour (fill); g.fillRoundedRectangle (r, 11); g.setColour (p.on ? p.colour : lift ? colours::faint : colours::line); g.drawRoundedRectangle (r.reduced (0.5f), 11, p.on ? 1.8f : 1.0f);
        if (hasMenu() && (lift || big == false)) { g.setColour (p.on ? colours::ivory.withAlpha (0.7f) : colours::faint); g.fillPath (iconPath (Icon::more, Rectangle<float> (15, 15).withCentre (dots (i).getCentre()))); }
        auto in = r.reduced (big ? 20.0f : 14.0f, big ? 14.0f : 9.0f); const bool two = p.note.isNotEmpty() && in.getHeight() > tag + name + 22; const float block = tag * 1.25f + name * 1.3f + (two ? 20.0f : 0.0f);
        if (big) in = in.withSizeKeepingCentre (in.getWidth(), std::min (in.getHeight(), std::max (block, in.getHeight() * 0.62f)));
        g.setColour (p.on ? Colours::white : p.used ? p.colour : colours::faint); g.setFont (text (tag, true)); g.drawText (p.tag, in.removeFromTop (tag * 1.25f), Justification::centredLeft);
        g.setColour (p.on ? Colours::white : p.used ? colours::ivory.withAlpha (0.86f) : colours::faint); g.setFont (text (std::min (name, in.getHeight() * 0.8f), true)); const auto line = in.removeFromTop (two ? name * 1.3f : std::min (in.getHeight(), name * 2.6f)); fitText (g, p.name, line, Justification::topLeft, two ? 1 : 2);
        if (two) { g.setColour (p.on ? colours::ivory.withAlpha (0.8f) : colours::faint.brighter (0.2f)); g.setFont (text (12.5f)); fitText (g, p.note, in.removeFromTop (18), Justification::centredLeft); }
    }
    const auto mode = modeColour (rig.footMode());
    for (int i : { modePad, tapPad })
    {
        const auto r = pads[(size_t) i].reduced (2); const bool first = i == modePad; auto fill = first ? colours::deck.interpolatedWith (mode, 0.13f) : colours::deck; if (i == held) fill = fill.brighter (0.25f); else if (i == hover) fill = fill.brighter (0.06f);
        g.setColour (fill); g.fillRoundedRectangle (r, 11); g.setColour (first ? mode : mode.withAlpha (0.55f)); g.drawRoundedRectangle (r.reduced (0.5f), 11, first ? 1.8f : 1.2f);
        const float k1 = std::clamp (high / 130, 1.0f, 1.7f); auto in = r.reduced (big ? 18.0f : 14.0f, 0).withSizeKeepingCentre (r.getWidth() - (big ? 36.0f : 28.0f), 60 * k1); g.setColour (colours::dim); g.setFont (caps (11 * std::min (k1, 1.35f))); g.drawText (first ? "MODO" : "TEMPO", in.removeFromTop (16 * k1), Justification::centredLeft);
        g.setColour (first ? mode : colours::ivory); g.setFont (text (20 * k1, true)); fitText (g, first ? upper (modeName (rig.footMode())) : String (roundToInt (rig.bpm())) + " BPM", in.removeFromTop (28 * k1), Justification::centredLeft);
        if (first) for (int k = 0; k < 3; ++k) { const bool now = k == (int) rig.footMode(); float x = in.getX() + (float) k * 9 + (k > (int) rig.footMode() ? 8.0f : 0.0f); g.setColour (now ? mode : colours::faint); g.fillRoundedRectangle (x, in.getY() + 5, now ? 13.0f : 5.0f, 5, 2.5f); }
        else { g.setColour (colours::faint.brighter (0.2f)); g.setFont (text (12 * std::min (k1, 1.35f))); fitText (g, "Pulsa al ritmo", in.removeFromTop (16 * k1), Justification::centredLeft); }
    }
}
int Board::padAt (Point<float> p) const { for (int i = 0; i < (int) pads.size(); ++i) if (pads[(size_t) i].contains (p)) return i; return -1; }
void Board::mouseMove (const MouseEvent& e)
{
    const int i = padAt (e.position); if (i != hover) { hover = i; repaint(); } setMouseCursor (i >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    setTooltip (i < 0 || big ? String() : i == modePad ? u8 ("Cambia lo que hacen los pulsadores. Tecla M") : i == tapPad ? u8 ("Pulsa varias veces al ritmo para marcar el tempo") : hasMenu() ? "Tecla " + String (i + 1) + u8 (". Clic derecho para más opciones") : "Tecla " + String (i + 1));
}
void Board::mouseDown (const MouseEvent& e)
{
    const int i = padAt (e.position); if (i < 0) return;
    if (i < kFeet && hasMenu() && (e.mods.isPopupMenu() || dots (i).contains (e.position) || (rig.footMode() == FootMode::pedals && rig.onFoot (i) == nullptr))) { menu (i); return; }
    if (e.mods.isPopupMenu()) return; held = i; repaint();
    if (i == modePad) rig.setFootMode ((FootMode) (((int) rig.footMode() + 1) % 3)); else if (i == tapPad) rig.tap(); else rig.pressFoot (i);
}
void Board::menu (int i)
{
    const auto area = localAreaToGlobal (pads[(size_t) i].toNearestInt()); if (rig.footMode() == FootMode::scenes) { if (onSceneMenu) onSceneMenu (i, area); return; }
    PopupMenu m; m.addSectionHeader ("Pulsador " + String (i + 1)); const auto* now = rig.onFoot (i);
    for (auto& s : rig.slots()) if (s.type->role != Role::split) m.addItem ((s.type->role == Role::join ? String ("Camino B") : u8 (s.type->name)) + (s.foot >= 0 && s.foot != i ? "  (" + String (s.foot + 1) + ")" : String()), true, now != nullptr && now->uid == s.uid, [this, uid = s.uid, i] { rig.setFoot (uid, i); });
    m.addSeparator(); m.addItem ("Ninguno", now != nullptr, now == nullptr, [this, i] { if (const auto* s = rig.onFoot (i)) rig.setFoot (s->uid, -1); }); m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (area));
}

// ------------------------------------------------------------------------------------------- Niveles
LevelCard::LevelCard (Rig& r, bool in) : rig (r), input (in), info { "", in ? "Ganancia de entrada" : "Volumen general", in ? -24.0f : -40.0f, in ? 24.0f : 12.0f, 0, Unit::dB }, button (in ? "Puerta" : "Silenciar", in ? u8 ("Puerta de ruido") : u8 ("Corta la salida"))
{
    setTitle (input ? "Entrada" : "Salida"); fader.setRange (info.min, info.max, 0.0); fader.setTitle (u8 (info.name)); fader.setDoubleClickReturnValue (true, 0.0); fader.setValue (target(), dontSendNotification); fader.setTooltip (u8 (info.name) + u8 (". Doble clic: 0 dB")); fader.setWantsKeyboardFocus (true);
    fader.textFromValueFunction = [this] (double v) { return formatValue (info, (float) v); }; fader.onValueChange = [this] { target() = (float) fader.getValue(); value.setText (formatValue (info, target()), dontSendNotification); };
    value.setFont (text (14.5f, true)); value.setJustificationType (Justification::centred); value.setEditable (false, true, false); value.setBorderSize ({ 0, 0, 0, 0 }); value.setText (formatValue (info, target()), dontSendNotification); value.setTooltip (u8 ("Doble clic para escribir el valor"));
    value.setColour (Label::backgroundWhenEditingColourId, colours::deck); value.onTextChange = [this] { const float v = std::clamp ((float) parseValue (info, value.getText()), info.min, info.max); target() = v; fader.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification); };
    button.size = 13; button.lit = input ? colours::accent : colours::warn; button.onClick = [this] { flag() = ! flag(); button.setToggleState (flag(), dontSendNotification); }; button.setToggleState (flag(), dontSendNotification);
    for (auto* c : std::initializer_list<Component*> { &fader, &value, &left, &button }) addAndMakeVisible (c); addChildComponent (right); right.setVisible (! input); left.setInterceptsMouseClicks (false, false); right.setInterceptsMouseClicks (false, false);
}
void LevelCard::Fader::paint (Graphics& g)
{
    const float x = (float) getWidth() * 0.5f, top = yOf (getMaximum()), bottom = yOf (getMinimum()), y = yOf (getValue()); g.setColour (Colours::white.withAlpha (0.09f)); g.fillRoundedRectangle (x - 2.5f, top, 5, bottom - top, 2.5f);
    g.setColour (colours::accent.withAlpha (0.85f)); g.fillRoundedRectangle (x - 2.5f, y, 5, bottom - y, 2.5f); const auto knob = Rectangle<float> (15, 15).withCentre ({ x, y }); g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (knob.expanded (2)); g.setColour (isMouseOverOrDragging() ? Colours::white : colours::accent.brighter (0.25f)); g.fillEllipse (knob);
    if (showsFocus (*this)) { g.setColour (colours::ivory); g.drawEllipse (knob.expanded (2), 1.2f); }
}
void LevelCard::resized()
{
    auto r = getLocalBounds().reduced (9, 0); r.removeFromTop (28); value.setBounds (r.removeFromTop (28)); r.removeFromTop (8); r.removeFromBottom (9); button.setBounds (r.removeFromBottom (30)); r.removeFromBottom (8);
    fader.setBounds (r.removeFromLeft (26)); auto m = r.removeFromRight (input ? 12 : 17).withTrimmedTop (6).withTrimmedBottom (6); if (input) left.setBounds (m); else { left.setBounds (m.removeFromLeft (8)); right.setBounds (m.removeFromRight (8)); }
}
void LevelCard::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); card (g, r, colours::panel, selected ? colours::accent : colours::line, 11); g.setColour (selected ? colours::accent : colours::dim); g.setFont (caps (11.5f)); g.drawText (input ? "ENTRADA" : "SALIDA", getLocalBounds().removeFromTop (28), Justification::centred);
    g.setColour (colours::deck); g.fillRoundedRectangle (value.getBounds().toFloat(), 6); g.setFont (text (10.5f)); const int step = getHeight() > 230 ? 1 : 2; int k = 0;
    for (double v = info.max; v >= info.min - 0.1; v -= input ? 12 : (v > 11 ? 12 : 10), ++k) { if (k % step != 0 && v != 0.0) continue; const float y = (float) fader.getY() + fader.yOf (v); g.setColour (v == 0.0 ? colours::ivory : colours::faint); g.drawText (String (roundToInt (v)).replace ("-", u8 ("−")), Rectangle<float> ((float) fader.getRight() - 1, y - 7, 24, 14), Justification::centredLeft); }
}
void LevelCard::poll()
{
    auto& e = rig.engine; if (input) left.set (e.inputPeak, e.inputClipped.exchange (false)); else { const bool lim = e.outputLimited.exchange (false); left.set (e.outputPeakL, lim); right.set (e.outputPeakR, lim); }
    if (flag() != button.getToggleState()) button.setToggleState (flag(), dontSendNotification); const float v = target();
    if (! fader.isMouseButtonDown() && ! value.isBeingEdited() && std::abs ((float) fader.getValue() - v) > 1.0e-4f) { fader.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification); }
}

// ------------------------------------------------------------------------------------------- Escenas y modos
SceneButton::SceneButton (Rig& r, int i) : Button ("Escena " + Rig::sceneTag (i)), rig (r), index (i) { refresh(); }
void SceneButton::refresh()
{
    const auto name = rig.sceneName (index), title = "Escena " + Rig::sceneTag (index) + (name.isNotEmpty() ? ": " + name : String()); setTitle (title); setToggleState (index == rig.scene(), dontSendNotification);
    setTooltip (title + u8 (". Recuerda qué bloques suenan y sus valores. Clic derecho: nombre, copiar o vaciar")); repaint();
}
void SceneButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool on = getToggleState(), used = rig.sceneUsed (index); const auto c = sceneColour (index);
    auto fill = on ? colours::deck.interpolatedWith (c, 0.34f) : used ? colours::raised : colours::stage; if (down) fill = fill.darker (0.25f); else if (over) fill = fill.brighter (0.12f); g.setColour (fill); g.fillRoundedRectangle (r, 7);
    g.setColour (on ? c : showsFocus (*this) ? colours::accent : colours::line); g.drawRoundedRectangle (r, 7, on ? 1.6f : 1.0f); g.setColour (on ? Colours::white : used ? colours::ivory : colours::faint); g.setFont (gsc::text (14, true)); g.drawText (Rig::sceneTag (index), getLocalBounds(), Justification::centred);
}
ModeSwitch::ModeSwitch (Rig& r) : rig (r)
{
    static constexpr const char* help[] { "Cada pulsador enciende o apaga un bloque", "Cada pulsador elige una escena", "Cada pulsador elige un preset del banco" };
    for (int i = 0; i < 3; ++i) { auto& b = modes[(size_t) i]; b = std::make_unique<BarButton> (modeName ((FootMode) i), u8 (help[i]) + ". Tecla M para cambiar"); b->size = 13; b->quiet = true; b->lit = modeColour ((FootMode) i); b->onClick = [this, i] { rig.setFootMode ((FootMode) i); }; addAndMakeVisible (*b); }
    refresh();
}
void ModeSwitch::refresh() { for (int i = 0; i < 3; ++i) modes[(size_t) i]->setToggleState ((int) rig.footMode() == i, dontSendNotification); }
void ModeSwitch::resized() { auto r = getLocalBounds().reduced (3); const int w = r.getWidth() / 3; for (auto& b : modes) b->setBounds (r.removeFromLeft (w).reduced (1, 0)); }
} // namespace gsc
