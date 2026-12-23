#include "Board.h"

namespace gsc
{
using namespace juce;

// ------------------------------------------------------------------------------------------- Pulsadores
Board::Board (Rig& r, bool large) : rig (r), big (large) { setTitle ("Pedalera"); setDescription (u8 ("Teclas 1 a 8 para pisar y M para cambiar de modo")); }

Board::Pad Board::describe (int i) const
{
    Pad p;
    if (rig.footMode() == FootMode::scenes)
    {
        p.on = i == rig.scene(); p.used = rig.sceneUsed (i); p.tag = Rig::sceneTag (i); p.name = rig.sceneName (i); p.colour = sceneColour (i); if (p.name.isEmpty()) p.name = p.used ? "Escena " + p.tag : u8 ("Vacía");
        if (p.used) for (auto& s : rig.slots()) if (s.type->role == Role::normal) { const auto& kept = s.scenes[(size_t) i]; p.lights.push_back ({ glow (*s.type), p.on || s.fixed || ! kept.has_value() ? s.block->on.load() : kept->on }); }      // qué bloques suenan en ella
    }
    else if (rig.footMode() == FootMode::presets)
    {
        const int k = rig.presetOnFoot (i); p.used = k >= 0; p.on = p.used && k == rig.currentIndex(); p.colour = modeColour (FootMode::presets);
        if (p.used) { const auto& e = rig.presets()[(size_t) k]; p.tag = presetCode (k); p.name = e.name; p.note = e.group; p.lights = presetLights (e); } else p.name = u8 ("Vacío");
    }
    else
    {
        p.tag = String (i + 1); const auto* s = p.slot = rig.onFoot (i); p.used = s != nullptr; p.colour = s != nullptr ? glow (*s->type) : colours::faint; p.name = s == nullptr ? String ("Sin asignar") : s->type->role == Role::join ? String ("Camino B") : u8 (s->type->name);
        if (s != nullptr) { p.on = s->block->engaged(); if (s->block->file.loaded) p.note = u8 (s->block->file.title); }
    }
    return p;
}
bool Board::isLit (int i) const
{
    if (rig.footMode() == FootMode::scenes) return i == rig.scene(); if (rig.footMode() == FootMode::presets) return rig.presetOnFoot (i) == rig.currentIndex() && rig.currentIndex() >= 0;
    const auto* s = rig.onFoot (i); return s != nullptr && s->block->engaged();
}
void Board::poll()
{
    std::vector<float> now { rig.bpm(), (float) rig.scene(), (float) rig.footMode(), (float) rig.currentIndex() }; for (auto& s : rig.slots()) now.push_back (s.block->engaged() ? 1.0f : 0.0f);
    if (now != seen)
    {
        // Lo que se acaba de encender destella, venga del ratón, del teclado o de un pedal MIDI.
        const bool same = seen.size() == now.size() && seen[2] == now[2] && seen[3] == now[3]; for (int i = 0; i < kFeet; ++i) { const bool on = isLit (i); if (on && ! lit[(size_t) i] && same && ! calm()) flash[(size_t) i] = 1; lit[(size_t) i] = on; }
        seen = std::move (now); repaint();
    }
    const auto pad = [this] (int i) { repaint (pads[(size_t) i].expanded (12).getSmallestIntegerContainer()); };
    for (int i = 0; i < (int) flash.size(); ++i) if (auto& f = flash[(size_t) i]; f > 0) { f = f < 0.04f ? 0 : f * 0.80f; pad (i); }
    if (const float b = beatLight (rig.bpm()); std::abs (b - beat) > 0.03f || (b == 0 && beat != 0)) { beat = b; pad (tapPad); }
}
void Board::resized()
{
    auto r = getLocalBounds().toFloat(); const float gap = big ? 12.0f : 9.0f, side = std::clamp (r.getWidth() * 0.155f, 128.0f, 230.0f), h = (r.getHeight() - gap) * 0.5f; auto column = r.removeFromRight (side); r.removeFromRight (gap); const float w = (r.getWidth() - gap * 3) / 4;
    for (int i = 0; i < kFeet; ++i) pads[(size_t) i] = { r.getX() + (w + gap) * (float) (i % 4), r.getY() + (h + gap) * (float) (i / 4), w, h };
    pads[modePad] = column.removeFromTop (h); pads[tapPad] = column.removeFromBottom (h);
}
void Board::paint (Graphics& g)
{
    for (int i = 0; i < (int) pads.size(); ++i) if (g.clipRegionIntersects (pads[(size_t) i].expanded (12).getSmallestIntegerContainer())) { if (i < kFeet) paintPad (g, i); else paintSide (g, i); }
}
// Un pulsador es una placa de cristal con su tira de luz abajo. Encendido, la tira ilumina la placa entera.
void Board::paintPad (Graphics& g, int i)
{
    const auto p = describe (i); const bool lift = i == hover, down = i == held; auto r = pads[(size_t) i].reduced (3); if (down) r = r.reduced (1.5f); const float high = pads[0].getHeight(), radius = big ? 18.0f : 14.0f, press = flash[(size_t) i];
    const float tag = big ? std::clamp (high * 0.105f, 18.0f, 32.0f) : std::clamp (high * 0.125f, 15.0f, 22.0f), name = big ? std::clamp (high * 0.135f, 22.0f, 42.0f) : std::clamp (high * 0.15f, 17.0f, 27.0f), bar = big ? 6.0f : 4.0f, dot = big ? 13.0f : 9.0f;
    if (p.on) halo (g, r, radius, p.colour.withMultipliedAlpha (0.75f + 0.25f * press), big ? 15.0f : 10.0f);
    glass (g, r, radius, p.on ? p.colour : Colours::white, (p.on ? 1.7f : p.used ? 0.72f : 0.26f) * (lift ? 1.35f : 1.0f));
    if (p.on) { shine (g, r, radius, { r.getCentreX(), r.getBottom() }, r.getWidth() * 0.80f, r.getHeight() * 1.15f, p.colour, 0.50f); g.setColour (p.colour.withAlpha (0.75f)); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.4f); }
    if (press > 0) shine (g, r, radius, { r.getCentreX(), r.getBottom() }, r.getWidth(), r.getHeight() * 1.5f, Colours::white, 0.45f * press);
    if (hasMenu() && (lift || ! big)) { g.setColour (p.on ? colours::ivory.withAlpha (0.8f) : colours::faint.withAlpha (lift ? 1.0f : 0.6f)); g.fillPath (iconPath (Icon::more, Rectangle<float> (15, 15).withCentre (dots (i).getCentre()))); }

    auto in = r.reduced (big ? 22.0f : 15.0f, big ? 20.0f : 11.0f); ledBar (g, in.removeFromBottom (bar), p.colour, p.on ? 1.0f : p.used ? 0.22f : 0.0f); in.removeFromBottom (big ? 14.0f : 8.0f);
    if (p.slot != nullptr && p.slot->type->role == Role::normal && in.getWidth() > 150)
    {
        // El propio aparato, encendido o apagado igual que en la cadena.
        const float room = in.getWidth() * (big ? 0.34f : 0.40f), tall = std::min (in.getHeight(), big ? 180.0f : 100.0f), natural = DeviceArt::width (*p.slot->type, tall), k = std::min (1.0f, room / natural); const auto art = Rectangle<float> (natural * k, tall * k).withCentre ({ in.getRight() - natural * k * 0.5f - (big ? 4.0f : 20.0f), in.getCentreY() });
        g.saveState(); if (! p.on) g.setOpacity (0.8f); DeviceArt::draw (g, art, *p.slot, false); g.restoreState(); in = in.withRight (art.getX() - 8);
    }
    if (! p.lights.empty() && in.getHeight() > tag + name + dot) lights (g, in.removeFromBottom (dot), p.lights, dot);
    const bool two = p.note.isNotEmpty() && in.getHeight() > tag * 1.25f + name * 1.3f + 18;
    g.setColour (p.on ? Colours::white : p.used ? p.colour : colours::faint.withAlpha (0.7f)); g.setFont (text (tag, true)); g.drawText (p.tag, in.removeFromTop (tag * 1.25f), Justification::centredLeft);
    g.setColour (p.on ? Colours::white : p.used ? colours::ivory.withAlpha (0.92f) : colours::faint.withAlpha (0.8f)); g.setFont (title (std::min (name, in.getHeight() * 0.8f))); const auto line = in.removeFromTop (two ? name * 1.3f : std::min (in.getHeight(), name * 2.6f)); fitText (g, p.name, line, Justification::topLeft, two ? 1 : 2);
    if (two) { g.setColour (p.on ? colours::ivory.withAlpha (0.8f) : colours::dim); g.setFont (text (big ? 15.0f : 12.5f)); fitText (g, p.note, in.removeFromTop (20), Justification::centredLeft); }
}
// A la derecha, el modo de la pedalera y el tempo, que late.
void Board::paintSide (Graphics& g, int i)
{
    const bool first = i == modePad, lift = i == hover; const auto mode = modeColour (rig.footMode()), tint = first ? mode : colours::accent; auto r = pads[(size_t) i].reduced (3); if (i == held) r = r.reduced (1.5f); const float high = pads[0].getHeight(), radius = big ? 18.0f : 14.0f;
    glass (g, r, radius, tint, (first ? 1.15f : 0.8f) * (lift ? 1.35f : 1.0f)); if (first) shine (g, r, radius, r.getTopRight(), r.getWidth(), r.getHeight() * 1.1f, mode, 0.20f); else shine (g, r, radius, { r.getCentreX(), r.getBottom() }, r.getWidth() * 0.9f, r.getHeight(), tint, 0.34f * beat); if (flash[(size_t) i] > 0) shine (g, r, radius, { r.getCentreX(), r.getBottom() }, r.getWidth(), r.getHeight() * 1.5f, Colours::white, 0.35f * flash[(size_t) i]);
    const float k = std::clamp (high / 130, 0.95f, 1.7f); auto in = r.reduced (big ? 22.0f : 15.0f, big ? 20.0f : 11.0f); const auto foot = in.removeFromBottom (big ? 6.0f : 4.0f);
    if (first) { const float w = (foot.getWidth() - 12) / 3; for (int m = 0; m < 3; ++m) ledBar (g, foot.withX (foot.getX() + (float) m * (w + 6)).withWidth (w), modeColour ((FootMode) m), m == (int) rig.footMode() ? 1.0f : 0.12f); } else ledBar (g, foot, tint, 0.10f + 0.90f * beat);
    g.setColour (colours::dim); g.setFont (caps (11 * std::min (k, 1.35f))); g.drawText (first ? "MODO" : "TEMPO", in.removeFromTop (16 * k), Justification::centredLeft); in.removeFromTop (2 * k);
    if (first) { g.setColour (mode.interpolatedWith (Colours::white, 0.25f)); g.setFont (title (22 * k)); fitText (g, modeName (rig.footMode()), in.removeFromTop (30 * k), Justification::centredLeft); }
    else { auto line = in.removeFromTop (32 * k); const auto bpm = String (roundToInt (rig.bpm())); g.setColour (colours::ivory); g.setFont (title (28 * k)); g.drawText (bpm, line, Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (13 * k, true)); g.drawText ("BPM", line.withTrimmedLeft (GlyphArrangement::getStringWidth (title (28 * k), bpm) + 7).translated (0, 4 * k), Justification::centredLeft); }
    if (in.getHeight() > 24) { g.setColour (colours::dim); g.setFont (text (12.5f * std::min (k, 1.35f))); fitText (g, first ? "Pulsa para cambiar" : "Pulsa al ritmo", in.removeFromTop (18 * k), Justification::centredLeft); }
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
    if (e.mods.isPopupMenu()) return; held = i; if (! calm()) flash[(size_t) i] = 1; repaint();
    if (i == modePad) rig.setFootMode ((FootMode) (((int) rig.footMode() + 1) % 3)); else if (i == tapPad) { rig.tap(); beatLight (rig.bpm(), true); } else rig.pressFoot (i);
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
    button.size = 13; button.lit = input ? colours::accent : colours::warn; button.onClick = [this] { flag() = ! flag(); button.setToggleState (flag(), dontSendNotification); repaint(); }; button.setToggleState (flag(), dontSendNotification);
    for (auto* c : std::initializer_list<Component*> { &fader, &value, &left, &button }) addAndMakeVisible (c); addChildComponent (right); right.setVisible (! input); left.setInterceptsMouseClicks (false, false); right.setInterceptsMouseClicks (false, false);
}
void LevelCard::Fader::paint (Graphics& g)
{
    const float x = (float) getWidth() * 0.5f, top = yOf (getMaximum()), bottom = yOf (getMinimum()), y = yOf (getValue()); const bool over = isMouseOverOrDragging(); g.setColour (Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (x - 2, top, 4, bottom - top, 2);
    const auto lit = Rectangle<float> (x - 2, y, 4, bottom - y); halo (g, lit, 2, colours::accent.withAlpha (0.55f), 5); g.setGradientFill (ColourGradient (Colours::white, 0, y, colours::accent.withAlpha (0.55f), 0, bottom, false)); g.fillRoundedRectangle (lit, 2);
    const auto cap = Rectangle<float> (20, 12).withCentre ({ x, y }); g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (cap.translated (0, 2).expanded (1), 6); g.setGradientFill (ColourGradient (Colours::white, 0, cap.getY(), colours::accent.darker (over ? 0.0f : 0.25f), 0, cap.getBottom(), false)); g.fillRoundedRectangle (cap, 5); g.setColour (colours::deck.withAlpha (0.65f)); g.fillRect (cap.withSizeKeepingCentre (12, 1.5f));
    if (showsFocus (*this)) { g.setColour (colours::ivory); g.drawRoundedRectangle (cap.expanded (3), 7, 1.2f); }
}
void LevelCard::resized()
{
    auto r = getLocalBounds().reduced (9, 0); r.removeFromTop (28); value.setBounds (r.removeFromTop (28)); r.removeFromTop (8); r.removeFromBottom (9); button.setBounds (r.removeFromBottom (30)); r.removeFromBottom (8);
    fader.setBounds (r.removeFromLeft (26)); auto m = r.removeFromRight (input ? 9 : 17).withTrimmedTop (6).withTrimmedBottom (6); if (input) left.setBounds (m); else { left.setBounds (m.removeFromLeft (7)); right.setBounds (m.removeFromRight (7)); }
}
void LevelCard::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); const bool hot = left.isClipping() || right.isClipping(), quiet = ! input && flag(); const auto tint = hot ? colours::danger : quiet ? colours::warn : selected ? colours::accent : Colours::white; glass (g, r, 14, tint, hot || quiet ? 1.3f : selected ? 1.25f : 0.8f);      // saturar enciende la tarjeta entera en rojo
    if (hot || quiet) shine (g, r, 14, { r.getCentreX(), r.getY() }, r.getWidth() * 1.2f, r.getHeight() * 0.6f, tint, 0.30f); if (selected) { g.setColour (colours::accent.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), 14, 1.2f); } g.setColour (hot || quiet ? tint : selected ? colours::accent : colours::dim); g.setFont (caps (11.5f)); g.drawText (input ? "ENTRADA" : "SALIDA", getLocalBounds().removeFromTop (28), Justification::centred);
    inset (g, value.getBounds().toFloat(), 8); g.setFont (text (10.5f)); const int step = getHeight() > 230 ? 1 : 2; int k = 0;
    for (double v = info.max; v >= info.min - 0.1; v -= input ? 12 : (v > 11 ? 12 : 10), ++k) { if (k % step != 0 && v != 0.0) continue; const float y = (float) fader.getY() + fader.yOf (v); g.setColour (v == 0.0 ? colours::ivory : colours::faint); g.drawText (String (roundToInt (v)).replace ("-", u8 ("−")), Rectangle<float> ((float) fader.getRight() + 2, y - 7, 24, 14), Justification::centredLeft); }
}
void LevelCard::poll()
{
    auto& e = rig.engine; const bool was = left.isClipping() || right.isClipping(); if (input) left.set (e.inputPeak, e.inputClipped.exchange (false)); else { const bool lim = e.outputLimited.exchange (false); left.set (e.outputPeakL, lim); right.set (e.outputPeakR, lim); }
    if (was != (left.isClipping() || right.isClipping())) repaint(); if (flag() != button.getToggleState()) { button.setToggleState (flag(), dontSendNotification); repaint(); } const float v = target();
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
    glass (g, r, 9, on ? c : Colours::white, (on ? 2.0f : used ? 0.7f : 0.25f) * (down ? 0.6f : over ? 1.6f : 1.0f)); if (on) { shine (g, r, 9, { r.getCentreX(), r.getBottom() }, r.getWidth(), r.getHeight() * 1.1f, c, 0.65f); g.setColour (c.withAlpha (0.85f)); g.drawRoundedRectangle (r.reduced (0.5f), 9, 1.2f); }
    if (used) ledBar (g, Rectangle<float> (on ? 14.0f : 8.0f, 2.5f).withCentre ({ r.getCentreX(), r.getBottom() - 5 }), c, on ? 1.0f : 0.38f); if (showsFocus (*this)) { g.setColour (colours::ivory); g.drawRoundedRectangle (r.reduced (1.5f), 8, 1); }
    g.setColour (on ? Colours::white : used ? colours::ivory : colours::faint.withAlpha (0.75f)); g.setFont (gsc::text (14, true)); g.drawText (Rig::sceneTag (index), getLocalBounds().withTrimmedBottom (used ? 4 : 0), Justification::centred);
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
