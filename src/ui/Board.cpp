#include "Board.h"

namespace gsc
{
using namespace juce;

int nextScene (const Rig& rig) { for (int i = rig.scene() + 1; i < kScenes; ++i) if (rig.sceneUsed (i)) return i; return -1; }
int nextPreset (const Rig& rig) { const int n = (int) rig.presets().size(); return n == 0 ? -1 : (rig.currentIndex() + 1) % n; }

// ------------------------------------------------------------------------------------------- Pulsadores
Board::Board (Rig& r, bool large) : rig (r), big (large) { setTitle ("Pedalera"); setDescription (u8 ("Teclas 1 a 8 para pisar y M para cambiar de modo")); }

Board::Pad Board::describe (int i) const
{
    Pad p;
    if (rig.footMode() == FootMode::scenes)
    {
        p.on = i == rig.scene(); p.used = rig.sceneUsed (i); p.next = i == nextScene (rig); p.tag = Rig::sceneTag (i); p.name = rig.sceneName (i); p.colour = colours::accent; if (p.name.isEmpty()) p.name = p.used ? "Escena " + p.tag : u8 ("Vacía");
        if (p.used) for (auto& s : rig.slots()) if (s.type->role == Role::normal) { const auto& kept = s.scenes[(size_t) i]; p.lights.push_back ({ glow (*s.type), p.on || s.fixed || ! kept.has_value() ? s.block->on.load() : kept->on }); }      // qué bloques suenan en ella
    }
    else if (rig.footMode() == FootMode::presets)
    {
        const int k = rig.presetOnFoot (i); p.used = k >= 0; p.on = p.used && k == rig.currentIndex(); p.next = p.used && ! p.on && k == nextPreset (rig); p.colour = colours::good;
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
    if (const float b = beatLight (rig.bpm()); std::abs (b - beat) > 0.03f || (b == 0 && beat != 0)) { beat = b; repaint (strip (tapPad).expanded (8).getSmallestIntegerContainer()); }      // late solo la franja: repintar toda la placa costaría más
}
void Board::resized()
{
    auto r = getLocalBounds().toFloat(); const float gap = big ? 12.0f : 9.0f;
    if (r.getWidth() < r.getHeight() * 1.15f)      // en una pantalla vertical, dos columnas
    {
        const float w = (r.getWidth() - gap) / 2, h = (r.getHeight() - gap * 4) / 5; for (int i = 0; i < (int) pads.size(); ++i) pads[(size_t) i] = { r.getX() + (w + gap) * (float) (i % 2), r.getY() + (h + gap) * (float) (i / 2), w, h }; return;
    }
    const float side = std::clamp (r.getWidth() * 0.155f, 128.0f, 230.0f), h = (r.getHeight() - gap) * 0.5f; auto column = r.removeFromRight (side); r.removeFromRight (gap); const float w = (r.getWidth() - gap * 3) / 4;
    for (int i = 0; i < kFeet; ++i) pads[(size_t) i] = { r.getX() + (w + gap) * (float) (i % 4), r.getY() + (h + gap) * (float) (i / 4), w, h };
    pads[modePad] = column.removeFromTop (h); pads[tapPad] = column.removeFromBottom (h);
}
void Board::paint (Graphics& g)
{
    for (int i = 0; i < (int) pads.size(); ++i) if (g.clipRegionIntersects (pads[(size_t) i].expanded (12).getSmallestIntegerContainer())) { if (i < kFeet) paintPad (g, i); else paintSide (g, i); }
}
// Un pulsador es una placa de cristal gris con una franja de su color abajo. Encendido se llena de ese color, con el texto en negro:
// en Pedales el del aparato, en Escenas cian porque es la elegida y en Presets verde porque es el que suena. La franja ámbar es la que sigue.
void Board::paintPad (Graphics& g, int i)
{
    const auto p = describe (i); const bool lift = i == hover, down = i == held; auto r = pads[(size_t) i].reduced (3); if (down) r = r.reduced (1.5f); const float high = pads[0].getHeight(), radius = big ? 20.0f : 16.0f, press = flash[(size_t) i];
    const float tag = big ? std::clamp (high * 0.105f, 18.0f, 32.0f) : std::clamp (high * 0.125f, 15.0f, 22.0f), name = big ? std::clamp (high * 0.135f, 22.0f, 42.0f) : std::clamp (high * 0.15f, 17.0f, 27.0f), bar = big ? 6.0f : 4.0f, dot = big ? 13.0f : 9.0f;
    if (p.on) stage::glow (g, r, radius, p.colour, 0.55f + 0.45f * press, big ? 11.0f : 8.0f);
    const auto fill = p.on ? stage::mix (p.colour, Colours::white, 0.55f * press + (lift ? 0.12f : 0.0f)) : lift ? stage::controlHover : p.used ? stage::control : colours::panel; stage::body (g, r, radius, fill, p.on, p.on ? p.colour : p.used ? colours::line : stage::hairline, p.used ? 0.88f : 0.60f);
    const auto ink = p.on ? stage::inkOn (p.colour) : p.used ? Colours::white : colours::faint, soft = p.on ? ink.withAlpha (0.78f) : p.used ? colours::dim : colours::faint, edge = p.next ? colours::next : rig.footMode() == FootMode::pedals ? p.colour : colours::dim;
    if (hasMenu() && (lift || ! big)) { g.setColour (soft); g.fillPath (iconPath (Icon::more, Rectangle<float> (15, 15).withCentre (dots (i).getCentre()))); }

    auto in = r.reduced (big ? 22.0f : 15.0f, big ? 20.0f : 11.0f); const auto strip = in.removeFromBottom (bar); if (! p.on) ledBar (g, strip, edge, ! p.used ? 0.0f : p.next ? 0.85f : rig.footMode() == FootMode::pedals ? 0.62f : 0.30f); in.removeFromBottom (big ? 14.0f : 8.0f);
    if (p.slot != nullptr && p.slot->type->role == Role::normal && in.getWidth() > 150)
    {
        // El propio aparato, encendido o apagado igual que en la cadena.
        const float room = in.getWidth() * (big ? 0.34f : 0.40f), tall = std::min (in.getHeight(), big ? 180.0f : 100.0f), natural = DeviceArt::width (*p.slot->type, tall), k = std::min (1.0f, room / natural); const auto art = Rectangle<float> (natural * k, tall * k).withCentre ({ in.getRight() - natural * k * 0.5f - (big ? 4.0f : 20.0f), in.getCentreY() });
        g.saveState(); if (! p.on) g.setOpacity (0.8f); DeviceArt::draw (g, art, *p.slot, false); g.restoreState(); in = in.withRight (art.getX() - 8);
    }
    if (! p.lights.empty() && in.getHeight() > tag + name + dot)
    {
        // Sobre el relleno encendido, los puntos van en un hueco negro para que cada color se distinga.
        const auto row = in.removeFromBottom (dot); if (p.on) { g.setColour (colours::canvas.withAlpha (0.88f)); const float step = std::min (dot * 1.7f, row.getWidth() / (float) p.lights.size()), w = step * (float) p.lights.size() - (step - std::min (dot, step * 0.8f)); g.fillRoundedRectangle (row.withWidth (w).expanded (dot * 0.55f, dot * 0.42f), dot * 0.9f); }
        lights (g, row, p.lights, dot);
    }
    const bool two = p.note.isNotEmpty() && in.getHeight() > tag * 1.25f + name * 1.3f + 18;
    g.setColour (p.on ? ink : p.used ? stage::onDark (edge) : colours::faint); g.setFont (text (tag, true)); g.drawText (p.tag, in.removeFromTop (tag * 1.25f), Justification::centredLeft);
    g.setColour (ink); g.setFont (title (std::min (name, in.getHeight() * 0.8f))); const auto line = in.removeFromTop (two ? name * 1.3f : std::min (in.getHeight(), name * 2.6f)); fitText (g, p.name, line, Justification::topLeft, two ? 1 : 2);
    if (two) { const float size = big ? std::clamp (high * 0.055f, 15.0f, 21.0f) : 12.5f; g.setColour (soft); g.setFont (text (size)); fitText (g, p.note, in.removeFromTop (size * 1.5f), Justification::centredLeft); }
}
// A la derecha, el modo de la pedalera y el tempo, que late en magenta como el click de SecuenciasSC.
void Board::paintSide (Graphics& g, int i)
{
    const bool first = i == modePad, lift = i == hover; const auto tint = first ? colours::accent : colours::beat; auto r = pads[(size_t) i].reduced (3); if (i == held) r = r.reduced (1.5f); const float high = pads[0].getHeight(), radius = big ? 20.0f : 16.0f, press = flash[(size_t) i];
    stage::body (g, r, radius, stage::mix (lift ? stage::controlHover : stage::control, Colours::white, 0.35f * press));
    const float k = std::clamp (high / 130, 0.95f, 1.7f); auto in = r.reduced (big ? 22.0f : 15.0f, big ? 20.0f : 11.0f); const auto foot = in.removeFromBottom (big ? 6.0f : 4.0f);
    if (first) { const float w = (foot.getWidth() - 12) / 3; for (int m = 0; m < 3; ++m) ledBar (g, foot.withX (foot.getX() + (float) m * (w + 6)).withWidth (w), tint, m == (int) rig.footMode() ? 1.0f : 0.0f); } else ledBar (g, foot, tint, 0.12f + 0.88f * beat);
    g.setColour (colours::dim); g.setFont (caps (11 * std::min (k, 1.35f))); g.drawText (first ? "MODO" : "TEMPO", in.removeFromTop (16 * k), Justification::centredLeft); in.removeFromTop (2 * k);
    if (first) { g.setColour (tint); g.setFont (title (22 * k)); fitText (g, modeName (rig.footMode()), in.removeFromTop (30 * k), Justification::centredLeft); }
    else { auto line = in.removeFromTop (32 * k); const auto bpm = String (roundToInt (rig.bpm())); g.setColour (Colours::white); g.setFont (title (28 * k)); g.drawText (bpm, line, Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (13 * k, true)); g.drawText ("BPM", line.withTrimmedLeft (GlyphArrangement::getStringWidth (title (28 * k), bpm) + 7).translated (0, 4 * k), Justification::centredLeft); }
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
    m.addSeparator(); m.addItem ("Ninguno", now != nullptr, now == nullptr, [this, i] { if (const auto* s = rig.onFoot (i)) rig.setFoot (s->uid, -1); }); m.showMenuAsync (PopupMenu::Options().withTargetComponent (*this).withTargetScreenArea (area));
}

// ------------------------------------------------------------------------------------------- Niveles
LevelCard::LevelCard (Rig& r, bool in) : rig (r), input (in), info { "", in ? "Ganancia de entrada" : "Volumen general", in ? -24.0f : -40.0f, in ? 24.0f : 12.0f, 0, Unit::dB }, button (in ? "Puerta" : "Silenciar", in ? u8 ("Puerta de ruido") : u8 ("Corta la salida"))
{
    setTitle (input ? "Entrada" : "Salida"); fader.setRange (info.min, info.max, 0.0); fader.setTitle (u8 (info.name)); fader.setDoubleClickReturnValue (true, 0.0); fader.setValue (target(), dontSendNotification); fader.setTooltip (u8 (info.name) + u8 (". Doble clic: 0 dB")); fader.setWantsKeyboardFocus (true);
    fader.textFromValueFunction = [this] (double v) { return formatValue (info, (float) v); }; fader.onValueChange = [this] { target() = (float) fader.getValue(); value.setText (formatValue (info, target()), dontSendNotification); };
    value.setFont (text (14.5f, true)); value.setJustificationType (Justification::centred); value.setEditable (false, true, false); value.setBorderSize ({ 0, 0, 0, 0 }); value.setText (formatValue (info, target()), dontSendNotification); value.setTooltip (u8 ("Doble clic para escribir el valor"));
    value.setColour (Label::backgroundWhenEditingColourId, colours::deck); value.onTextChange = [this] { const float v = std::clamp ((float) parseValue (info, value.getText()), info.min, info.max); target() = v; fader.setValue (v, dontSendNotification); value.setText (formatValue (info, v), dontSendNotification); };
    button.size = 13; button.lit = input ? colours::accent : colours::muted; button.onClick = [this] { flag() = ! flag(); button.setToggleState (flag(), dontSendNotification); repaint(); }; button.setToggleState (flag(), dontSendNotification);
    for (auto* c : std::initializer_list<Component*> { &fader, &value, &left, &button }) addAndMakeVisible (c); addChildComponent (right); right.setVisible (! input); left.setInterceptsMouseClicks (false, false); right.setInterceptsMouseClicks (false, false);
}
void LevelCard::Fader::paint (Graphics& g)
{
    const float x = (float) getWidth() * 0.5f, top = yOf (getMaximum()), bottom = yOf (getMinimum()), y = yOf (getValue()); const bool over = isMouseOverOrDragging(); const auto rail = Rectangle<float> (5, bottom - top).withPosition (x - 2.5f, top);
    g.setColour (stage::meterBlack); g.fillRoundedRectangle (rail, 2.5f); g.setColour (colours::line); g.drawRoundedRectangle (rail, 2.5f, 1); g.setColour (colour); g.fillRoundedRectangle (Rectangle<float> (3, bottom - y).withPosition (x - 1.5f, y), 1.5f);
    // Tapa de cristal con el color del canal en el centro.
    const auto cap = Rectangle<float> (24, 18).withCentre ({ x, y }); g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (cap.translated (0, 2), 7); const auto lift = [over] (uint32 a, uint32 b) { return Colour (over ? b : a); };
    ColourGradient metal (lift (0xff667089, 0xff8e9ab6), 0, cap.getY(), lift (0xff444d61, 0xff66718a), 0, cap.getBottom(), false); metal.addColour (0.42, lift (0xff3a4152, 0xff515b72)); metal.addColour (0.60, lift (0xff2d3442, 0xff434c60)); g.setGradientFill (metal); g.fillRoundedRectangle (cap, 7);
    ColourGradient edge (Colours::white.withAlpha (0.85f), cap.getTopLeft(), Colours::white.withAlpha (0.50f), cap.getBottomRight(), false); edge.addColour (0.45, Colours::white.withAlpha (0.12f)); g.setGradientFill (edge); g.drawRoundedRectangle (cap.reduced (0.5f), 7, 1);
    g.setColour (stage::onDark (colour)); g.fillRoundedRectangle (cap.withSizeKeepingCentre (14, 3), 1.5f);
    if (showsFocus (*this)) { g.setColour (Colours::white); g.drawRoundedRectangle (cap.expanded (2), 9, 1.2f); }
}
void LevelCard::resized()
{
    auto r = getLocalBounds().reduced (9, 0); r.removeFromTop (34); value.setBounds (r.removeFromTop (28)); r.removeFromTop (6); r.removeFromBottom (9); button.setBounds (r.removeFromBottom (30)); r.removeFromBottom (8);
    fader.setBounds (r.removeFromLeft (28)); auto m = r.removeFromRight (input ? 9 : 17).withTrimmedTop (6).withTrimmedBottom (6); if (input) left.setBounds (m); else { left.setBounds (m.removeFromLeft (7)); right.setBounds (m.removeFromRight (7)); }
}
// Un canal como los de SecuenciasSC: la cabecera llena de su color mientras pasa sonido (lima la guitarra, verde la salida) y gris, con solo la franja, si está cortado.
void LevelCard::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); const bool hot = left.isClipping() || right.isClipping(), open = isOpen(); const auto own = input ? colours::guitar : colours::good, tint = hot ? colours::danger : own; const auto head = r.withHeight (28);
    const auto glass = hot || open ? stage::mix (colours::panel, tint, 0.14f) : colours::panel; if (left.getBounds().getUnion (right.isVisible() ? right.getBounds() : left.getBounds()).expanded (2).contains (g.getClipBounds())) { stage::fill (g, r, 14, glass); return; }      // solo se movió el medidor
    stage::body (g, r, 14, glass, false, selected ? colours::accent : hot || open ? tint.withAlpha (0.55f) : colours::line);
    {
        const Graphics::ScopedSaveState save (g); g.reduceClipRegion (head.toNearestInt()); const auto cap = r.reduced (1);
        if (hot || open) { g.setGradientFill (ColourGradient (stage::mix (tint, Colours::white, 0.28f), 0, 0, tint, 0, head.getBottom(), false)); g.fillRoundedRectangle (cap, 13); }
        else { g.setColour (stage::off); g.fillRoundedRectangle (cap, 13); g.reduceClipRegion (head.withHeight (4).toNearestInt()); g.setColour (tint); g.drawRoundedRectangle (cap.reduced (1), 13, 2); }
    }
    if (selected) { g.setColour (colours::accent); g.drawRoundedRectangle (r.reduced (1), 13, 2); }
    g.setColour (hot || open ? stage::inkOn (tint) : colours::dim); g.setFont (text (13, true)); g.drawText (input ? "Entrada" : "Salida", head, Justification::centred);
    inset (g, value.getBounds().toFloat(), 14, colours::line); g.setFont (text (11.5f)); const int step = getHeight() > 230 ? 1 : 2; int k = 0;
    for (double v = info.max; v >= info.min - 0.1; v -= input ? 12 : (v > 11 ? 12 : 10), ++k) { if (k % step != 0 && v != 0.0) continue; const float y = (float) fader.getY() + fader.yOf (v); g.setColour (v == 0.0 ? colours::ivory : colours::dim); g.drawText (String (roundToInt (v)).replace ("-", u8 ("−")), Rectangle<float> ((float) fader.getRight() + 1, y - 7, 24, 14), Justification::centredLeft); }
}
void LevelCard::poll()
{
    auto& e = rig.engine; const bool was = left.isClipping() || right.isClipping(); if (input) left.set (e.inputPeak, e.inputClipped.exchange (false)); else { const bool lim = e.outputLimited.exchange (false); left.set (e.outputPeakL, lim); right.set (e.outputPeakR, lim); }
    if (was != (left.isClipping() || right.isClipping()) || shownOpen != isOpen()) { shownOpen = isOpen(); fader.colour = shownOpen ? (input ? colours::guitar : colours::good) : colours::faint; repaint(); } if (flag() != button.getToggleState()) { button.setToggleState (flag(), dontSendNotification); repaint(); } const float v = target();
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
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool on = getToggleState(), used = rig.sceneUsed (index); const auto c = colours::accent;
    stage::body (g, r, 9, on ? c : over || down ? stage::controlHover : used ? stage::control : colours::panel, on, on ? c : used ? colours::line : stage::hairline, used ? 0.88f : 0.60f);
    const bool next = index == nextScene (rig); if (used && ! on) ledBar (g, Rectangle<float> (10, 2.5f).withCentre ({ r.getCentreX(), r.getBottom() - 5 }), next ? colours::next : colours::dim, next ? 0.85f : 0.45f); if (showsFocus (*this)) { g.setColour (on ? colours::canvas : Colours::white); g.drawRoundedRectangle (r.reduced (2), 7, 1.2f); }
    g.setColour (on ? stage::inkOn (c) : used ? Colours::white : colours::faint); g.setFont (gsc::text (14, true)); g.drawText (Rig::sceneTag (index), getLocalBounds().withTrimmedBottom (used && ! on ? 4 : 0), Justification::centred);
}
ModeSwitch::ModeSwitch (Rig& r) : rig (r)
{
    static constexpr const char* help[] { "Cada pulsador enciende o apaga un bloque", "Cada pulsador elige una escena", "Cada pulsador elige un preset del banco" };
    for (int i = 0; i < 3; ++i) { auto& b = modes[(size_t) i]; b = std::make_unique<BarButton> (modeName ((FootMode) i), u8 (help[i]) + ". Tecla M para cambiar"); b->size = 13; b->quiet = true; b->onClick = [this, i] { rig.setFootMode ((FootMode) i); }; addAndMakeVisible (*b); }
    refresh();
}
void ModeSwitch::refresh() { for (int i = 0; i < 3; ++i) modes[(size_t) i]->setToggleState ((int) rig.footMode() == i, dontSendNotification); }
void ModeSwitch::resized() { auto r = getLocalBounds().reduced (3); const int w = r.getWidth() / 3; for (auto& b : modes) b->setBounds (r.removeFromLeft (w).reduced (1, 0)); }
} // namespace gsc
