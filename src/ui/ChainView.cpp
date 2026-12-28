#include "ChainView.h"

namespace gsc
{
using namespace juce;

static const char* groupName (Group g)
{
    switch (g) { case Group::dynamics: return "Dinámica"; case Group::gain: return "Ganancia"; case Group::amp: return "Amplificador"; case Group::cab: return "Cabina";
                 case Group::tone: return "Tono"; case Group::modulation: return "Modulación"; case Group::time: return "Tiempo"; case Group::pitch: return "Afinación"; case Group::routing: return "Caminos"; }
    return "";
}

void showAddMenu (Component& near, Rig& rig, int position, bool lower, std::function<void (std::uint32_t)> added)
{
    PopupMenu m; const auto& types = blockTypes();
    if (! rig.canAdd()) m.addItem (u8 ("La cadena ya tiene ") + String (kMaxBlocks) + u8 (" bloques, el máximo"), false, false, [] {});
    else for (auto group : { Group::gain, Group::amp, Group::cab, Group::dynamics, Group::tone, Group::modulation, Group::time, Group::pitch })
    {
        m.addSectionHeader (u8 (groupName (group)));
        for (auto& t : types) if (t.group == group)
        {
            // Los tipos con varios aparatos abren su lista; cada uno dice de qué marca y modelo sale.
            const auto swatch = [] (Colour c) { auto icon = std::make_unique<DrawableRectangle>(); icon->setRectangle (Rectangle<float> (0, 0, 14, 14)); icon->setCornerSize ({ 3, 3 }); icon->setFill (c); return icon; };
            const auto item = [&] (const ModelInfo* model, const String& id) { PopupMenu::Item i (deviceName (t, model)); i.action = [&rig, position, lower, added, id] { if (const auto uid = rig.addBlock (id, position, {}, lower)) added (uid); }; i.image = swatch (glow (t, model)); if (model != nullptr) i.shortcutKeyDescription = inspiration (*model); return i; };
            if (t.models.size() < 2) { m.addItem (item (t.model (0), u8 (t.id))); continue; }
            PopupMenu list; for (int i = 0; i < (int) t.models.size(); ++i) list.addItem (item (&t.models[(size_t) i], u8 (t.id) + "#" + String (i))); m.addSubMenu (u8 (t.name), list, true, swatch (glow (t)));
        }
    }
    if (rig.canAdd (2) && rig.section (position).first < 0) { m.addSectionHeader (u8 (groupName (Group::routing))); m.addItem (u8 ("Dos caminos en paralelo"), [&rig, position, added] { if (const auto uid = rig.addBlock ("separar", position)) added (uid); }); }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (near).withMaximumNumColumns (2).withMinimumNumColumns (2));
}

void addMidiItems (PopupMenu& m, Rig& rig, std::uint32_t uid, int param)
{
    if (param >= 0) m.addItem (u8 ("Aprender MIDI: mueve el pedal o la perilla"), [&rig, uid, param] { rig.learn (uid, param, MidiMap::Kind::value); });
    else
    {
        m.addItem (u8 ("Aprender MIDI: cada pulsación cambia"), [&rig, uid] { rig.learn (uid, -1, MidiMap::Kind::press); });
        m.addItem (u8 ("Aprender MIDI: interruptor encendido o apagado"), [&rig, uid] { rig.learn (uid, -1, MidiMap::Kind::latch); });
    }
    if (const auto* map = rig.mapping (uid, param)) m.addItem ("Quitar " + Rig::midiName (map->cc), [&rig, uid, param] { rig.forget (uid, param); });
}

PopupMenu blockMenu (Rig& rig, std::uint32_t uid, std::function<void (std::uint32_t)> select)
{
    PopupMenu m; auto* s = rig.find (uid); if (s == nullptr) return m; const auto role = s->type->role;
    if (role == Role::split) { m.addItem (u8 ("Quitar los dos caminos"), [&rig, uid] { rig.removeBlock (uid); }); return m; }
    m.addItem (role == Role::join ? (s->block->on ? u8 ("Dejar solo el camino A") : "Sonar los dos caminos") : String (s->block->on ? "Apagar" : "Encender"), [&rig, uid] { if (auto* x = rig.find (uid)) rig.setOn (uid, ! x->block->on); });
    if (role == Role::normal)
    {
        m.addItem ("Duplicar", rig.canAdd(), false, [&rig, uid, select] { if (const auto c = rig.duplicateBlock (uid)) select (c); });
        int at = 0; for (auto& x : rig.slots()) { if (x.uid == uid) break; ++at; }
        if (rig.section (at).first < 0) m.addItem (u8 ("Poner una copia en paralelo"), rig.canAdd (3), false, [&rig, uid, select] { if (const auto c = rig.addInParallel (uid)) select (c); });
        else m.addItem (s->lower ? "Pasar al camino A" : "Pasar al camino B", [&rig, uid, at, to = ! s->lower] { rig.moveBlock (uid, at, to); });
    }
    m.addItem (role == Role::join ? u8 ("Quitar los dos caminos") : String ("Quitar"), [&rig, uid] { rig.removeBlock (uid); });
    PopupMenu feet; for (int i = 0; i < kFeet; ++i) { const auto* o = rig.onFoot (i); feet.addItem (String (i + 1) + (o != nullptr && o->uid != uid ? "  (" + deviceName (*o->block) + ")" : String()), true, s->foot == i, [&rig, uid, i] { rig.setFoot (uid, i); }); }
    feet.addSeparator(); feet.addItem ("Ninguno", true, s->foot < 0, [&rig, uid] { rig.setFoot (uid, -1); });
    m.addSeparator(); m.addSubMenu ("Pulsador de la pedalera", feet); m.addItem ("Igual en todas las escenas", true, s->fixed, [&rig, uid] { if (auto* x = rig.find (uid)) rig.setFixed (uid, ! x->fixed); });
    m.addSeparator(); addMidiItems (m, rig, uid, -1);
    return m;
}

ChainView::ChainView (Rig& r) : rig (r)
{
    setWantsKeyboardFocus (true); setTitle (u8 ("Cadena de señal")); setDescription (u8 ("Flechas para elegir, espacio para encender o apagar, Alt y flechas para mover, Suprimir para quitar"));
    for (auto* m : { &inMeter, &outL, &outR }) { m->setInterceptsMouseClicks (false, false); m->horizontal = true; addChildComponent (m); }
}

void ChainView::select (Selection s)
{
    selection = s;
    if (s.kind == Selection::Kind::block) for (auto& t : tiles) if (t.uid == s.uid)
    { if (t.box.getX() < viewport.getX() + 10) setScroll (scroll - (viewport.getX() + 24 - t.box.getX())); else if (t.box.getRight() > viewport.getRight() - 10) setScroll (scroll + t.box.getRight() - viewport.getRight() + 24); break; }
    repaint();
}
void ChainView::showMeters (bool b) { for (auto* m : { &inMeter, &outL, &outR }) m->setVisible (b); }
void ChainView::change (Selection s) { select (s); if (onSelect) onSelect (s); }
void ChainView::rebuild() { dragging = hoverTile = -1; std::erase_if (pictures, [this] (const auto& p) { return rig.find (p.first) == nullptr; }); layout(); repaint(); }
void ChainView::setScroll (float s) { scroll = std::clamp (s, 0.0f, std::max (0.0f, content - viewport.getWidth())); layout(); repaint(); }

static constexpr float kCaption = 50;             // alto del rótulo que va al pie de cada aparato
// Coloca los aparatos a una escala dada y devuelve dónde acaba la fila.
float ChainView::place (float scale, float x)
{
    const auto& slots = rig.slots(); const int n = (int) slots.size(); tiles.clear(); gaps.clear(); forks.clear();
    const float gap = 36 * std::max (scale, 0.7f), cy = viewport.getCentreY(), forks_ = std::any_of (slots.begin(), slots.end(), [] (auto& s) { return s.type->role == Role::split; }) ? 1.0f : 0.0f, tall = std::min (viewport.getHeight() - 12 - (captions ? forks_ * kCaption * 2 : 0.0f), 240.0f - 30 * forks_) * scale, low = std::min (viewport.getHeight() * 0.5f - (captions ? 52.0f : 12.0f), 158.0f) * scale; spacing = gap;
    const auto type = [&] (int i) -> const BlockType& { return *slots[(size_t) i].type; };
    x += gap;
    for (int i = 0; i < n; ++i)
    {
        gaps.push_back ({ { x - gap * 0.5f, cy }, i, false, false });
        if (type (i).role != Role::split) { const float w = DeviceArt::width (type (i), tall); tiles.push_back ({ slots[(size_t) i].uid, { x, cy - tall * 0.5f, w, tall } }); x += w + gap; continue; }
        int end = i + 1; while (type (end).role != Role::join) ++end;          // la cadena siempre trae su pareja
        Fork f; const float node = DeviceArt::width (type (i), tall), nodeH = std::min (tall, 72.0f); f.top = cy - low * 0.5f - 9; f.bottom = cy + low * 0.5f + 9;
        f.split = { x, cy - nodeH * 0.5f, node, nodeH }; tiles.push_back ({ slots[(size_t) i].uid, f.split }); x += node + gap;
        int firstB = i + 1; while (firstB < end && ! slots[(size_t) firstB].lower) ++firstB;
        std::array<float, 2> width { gap, gap }; for (int k = i + 1; k < end; ++k) width[slots[(size_t) k].lower ? 1 : 0] += DeviceArt::width (type (k), low) + gap;
        const float room = std::max ({ width[0], width[1], 84.0f * scale });
        for (int lane = 0; lane < 2; ++lane)
        {
            const float y = lane == 0 ? f.top : f.bottom; float at = x + (room - width[(size_t) lane]) * 0.5f; const int from = lane == 0 ? i + 1 : firstB, to = lane == 0 ? firstB : end;
            for (int k = from; k < to; ++k)
            {
                gaps.push_back ({ { at, y }, k, lane == 1, true }); at += gap * 0.5f; const float w = DeviceArt::width (type (k), low);
                tiles.push_back ({ slots[(size_t) k].uid, { at, y - low * 0.5f, w, low } }); (lane == 0 ? f.a : f.b).push_back (tiles.back().box); at += w + gap * 0.5f;
            }
            gaps.push_back ({ { from == to ? x + room * 0.5f : at, y }, to, lane == 1, true });
        }
        x += room + gap; f.join = { x, cy - nodeH * 0.5f, node, nodeH }; tiles.push_back ({ slots[(size_t) end].uid, f.join }); x += node + gap; forks.push_back (std::move (f)); i = end;
    }
    gaps.push_back ({ { n == 0 ? viewport.getCentreX() : x - gap * 0.5f, cy }, n, false, false });
    return x;
}

static constexpr float kSmallest = 0.49f;        // más pequeños, los aparatos dejan de leerse
void ChainView::layout()
{
    captions = getHeight() > 215; const bool forked = std::any_of (rig.slots().begin(), rig.slots().end(), [] (auto& s) { return s.type->role == Role::split; });
    auto r = getLocalBounds().toFloat().reduced (10, captions ? 8.0f : 12.0f).withTrimmedBottom (captions && ! forked ? kCaption : 0.0f); const float io = 66;      // abajo queda sitio para la marca y el modelo
    inBox = r.removeFromLeft (io).withSizeKeepingCentre (io, std::min (92.0f, r.getHeight())); outBox = r.removeFromRight (io).withSizeKeepingCentre (io, std::min (92.0f, r.getHeight())); viewport = r;
    // Si no cabe, primero se encogen los aparatos y solo después aparece el desplazamiento.
    float scale = 1; for (int i = 0; i < 5; ++i) { content = place (scale, 0); if (content <= r.getWidth() || scale <= kSmallest) break; scale = std::max (kSmallest, scale * (r.getWidth() - 1) / content); } content = place (scale, 0);
    scroll = std::clamp (scroll, 0.0f, std::max (0.0f, content - r.getWidth()));
    const float end = place (scale, r.getX() - scroll);
    // Huecos de pedal hasta la salida.
    spare.clear(); const float gap = 36 * std::max (scale, 0.7f), h = std::min (r.getHeight() - 12 - (captions && forked ? kCaption * 2 : 0.0f), forked ? 210.0f : 240.0f) * scale, w = std::max (70.0f, h * 0.60f);
    if (rig.canAdd()) if (const int n = (int) ((r.getRight() - end) / (w + gap)); n > 0) { const float each = (r.getRight() - end - gap * (float) n) / (float) n, wide = std::min (each, w * 1.35f); for (int i = 0; i < n; ++i) spare.push_back ({ end + (float) i * (wide + gap), r.getCentreY() - h * 0.5f, wide, h }); }
    inMeter.setBounds (inBox.withTop (inBox.getBottom() - 14).withHeight (5).reduced (9, 0).toNearestInt());
    outL.setBounds (outBox.withTop (outBox.getBottom() - 17).withHeight (4).reduced (9, 0).toNearestInt()); outR.setBounds (outL.getBounds().translated (0, 6)); connect();
}

int ChainView::gapNear (Point<float> p) const
{
    const auto far = [&] (const Gap& g) { return std::abs (g.at.x - p.x) + (g.lane ? std::abs (g.at.y - p.y) * 0.8f : 0.0f); };
    int best = 0; for (int i = 1; i < (int) gaps.size(); ++i) if (far (gaps[(size_t) i]) < far (gaps[(size_t) best])) best = i; return best;
}
int ChainView::tileAt (Point<float> p) const { if (viewport.contains (p)) for (int i = 0; i < (int) tiles.size(); ++i) if (tiles[(size_t) i].box.contains (p)) return i; return -1; }

// Cada tramo sabe quién lo alimenta. Así, un bloque apagado deja pasar la luz que le llega.
void ChainView::connect()
{
    std::vector<float> old; for (auto& w : wires) old.push_back (w.level); wires.clear(); if (tiles.size() != rig.slots().size()) return; const float y = viewport.getCentreY(); const int n = (int) tiles.size();
    const auto add = [&] (Path p, std::uint32_t from, int before) { const float at = p.getBounds().getX(), length = p.getLength(); wires.push_back ({ std::move (p), at, length, from, before, colours::ivory, wires.size() < old.size() ? old[wires.size()] : 0.0f }); return (int) wires.size() - 1; };
    const auto straight = [] (float a, float b, float at) { Path p; p.startNewSubPath (a, at); p.lineTo (std::max (a, b), at); return p; };
    float x = inBox.getRight(); std::uint32_t from = 0; int before = -1; size_t fork = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto& s = rig.slots()[(size_t) i]; const auto& box = tiles[(size_t) i].box; const int into = add (straight (x, box.getX(), y), from, before);
        if (s.type->role != Role::split || fork >= forks.size()) { x = box.getRight(); from = s.uid; before = into; continue; }
        const auto& f = forks[fork++]; int end = i + 1; while (end < n && rig.slots()[(size_t) end].type->role != Role::join) ++end; const float a = f.split.getCentreX(), b = f.join.getCentreX(); int last = into;
        for (const bool lower : { false, true })
        {
            const float ly = lower ? f.bottom : f.top; Path p; p.startNewSubPath (a, y); p.lineTo (a, ly); std::uint32_t source = s.uid; int prior = into;
            for (int k = i + 1; k < end; ++k) if (rig.slots()[(size_t) k].lower == lower) { const auto& t = tiles[(size_t) k].box; p.lineTo (t.getX(), ly); prior = add (p.createPathWithRoundedCorners (12), source, prior); source = tiles[(size_t) k].uid; p.clear(); p.startNewSubPath (t.getRight(), ly); }
            p.lineTo (b, ly); p.lineTo (b, y); const int w = add (p.createPathWithRoundedCorners (12), source, prior); if (! lower) last = w;
        }
        if (end >= n) return; x = f.join.getRight(); from = tiles[(size_t) end].uid; before = last; i = end;
    }
    add (straight (x, outBox.getX(), y), from, before); energise();
}
bool ChainView::energise()
{
    auto& e = rig.engine; bool moved = false; const float input = e.inputEnabled ? loudness (e.inputPeak) : 0.0f; sounding.clear();
    const auto ease = [&moved] (float& shown, float target) { const float next = target > shown ? target : std::max (target, shown * 0.86f - 0.004f); if (std::abs (next - shown) > 0.004f) moved = true; shown = next; };
    std::vector<float> live (wires.size()); ease (inLevel, input); ease (outLevel, e.outputMute ? 0.0f : loudness (std::max (e.outputPeakL, e.outputPeakR)));
    for (size_t i = 0; i < wires.size(); ++i)
    {
        auto& w = wires[i]; const auto* s = w.from != 0 ? rig.find (w.from) : nullptr; const bool on = s != nullptr && s->block->on; const bool known = isPositiveAndBelow (w.before, (int) i);
        live[i] = s == nullptr ? input : on ? loudness (s->block->meter) : known ? live[(size_t) w.before] : 0.0f; if (s != nullptr) sounding[w.from] = std::max (0.0f, on ? live[i] : 0.0f);
        const auto c = s == nullptr ? colours::good : on && s->type->role == Role::normal ? glow (*s->block) : known ? wires[(size_t) w.before].colour : colours::good; if (c != w.colour) { w.colour = c; moved = true; } ease (w.level, live[i]);
    }
    return moved;
}

static void plus (Graphics& g, Point<float> c, float radius, bool lit)
{
    const auto r = Rectangle<float> (radius * 2, radius * 2).withCentre (c); if (lit) { stage::glow (g, r, radius, colours::accent, 0.8f, 7); stage::body (g, r, radius, colours::accent, true, colours::accent); } else { g.setColour (colours::canvas); g.fillEllipse (r); g.setColour (colours::line); g.drawEllipse (r.reduced (0.5f), 1); }
    g.setColour (lit ? stage::inkLit (colours::accent) : colours::dim); const float a = radius * 0.45f, w = lit ? 2.2f : 1.2f; g.fillRect (Rectangle<float> (a * 2, w).withCentre (c)); g.fillRect (Rectangle<float> (w, a * 2).withCentre (c));
}

// Luz en el suelo, al pie de cada aparato: solo si está encendido, y más fuerte cuanto más suena.
void ChainView::paintLight (Graphics& g)
{
    for (int i = 0; i < (int) tiles.size(); ++i) if (i != dragging) if (const auto* s = rig.find (tiles[(size_t) i].uid); s != nullptr && s->type->role == Role::normal && s->block->on)
    {
        const auto& b = tiles[(size_t) i].box; const auto c = glow (*s->block); const float level = levelOf (s->uid); const Point<float> foot (b.getCentreX(), b.getBottom() + 2);
        bloom (g, foot, b.getWidth() * 0.80f, std::max (12.0f, b.getHeight() * 0.13f), c, 0.12f + 0.40f * level);
    }
}
void ChainView::paintWires (Graphics& g)
{
    g.setColour (stage::meterBlack); for (auto& w : wires) cable (g, w.path, 7);
    for (auto& w : wires) neon (g, w.path, w.colour, 2.8f, w.level);
    // Destellos que viajan de la entrada a la salida mientras hay señal.
    if (calm()) return; constexpr float every = 104; for (auto& w : wires) if (w.level > 0.06f) for (float d = every - std::fmod (w.start - travel + every * 1000, every); d < w.length; d += every) { const auto p = w.path.getPointAlongPath (d); bloom (g, p, 17, 17, w.colour, w.level); g.setColour (Colours::white.withAlpha (0.35f + 0.65f * w.level)); g.fillEllipse (Rectangle<float> (6, 6).withCentre (p)); }
}
// Al pie de cada aparato, de dónde sale: la marca y el modelo que lo inspiran.
void ChainView::paintCaption (Graphics& g, Rectangle<float> r, const Slot& s, bool above) const
{
    const auto* m = s.block->model(); const bool own = s.type->group == Group::cab && s.block->file.loaded, on = s.block->on; if (m == nullptr) return;
    const auto maker = own ? u8 ("Tu respuesta") : s.type->file == FileKind::nam ? String ("Captura NAM") : u8 (m->maker), gear = own ? String ("archivo IR") : s.type->file == FileKind::nam ? u8 (m->gear) : gearName (*m); auto top = r.removeFromTop (17);
    if (above) { r = r.withHeight (15); } g.setColour (on ? stage::mix (glow (*s.block), Colours::white, 0.45f) : colours::dim); g.setFont (text (14, true)); fitText (g, maker, top, Justification::centred);
    g.setColour (on ? stage::mix (colours::dim, Colours::white, 0.25f) : colours::dim.withAlpha (0.85f)); g.setFont (text (13)); g.drawFittedText (gear, r.toNearestInt(), Justification::centredTop, above ? 1 : 2, 0.8f);
}
// El dibujo de cada aparato, con su rótulo, se guarda hecho: la luz cambia treinta veces por segundo, él no.
void ChainView::paintDevice (Graphics& g, const Tile& tile, const Slot& s, Point<float> offset, int caption)
{
    const bool chosen = selection.kind == Selection::Kind::block && selection.uid == s.uid; if (! captions || s.type->role != Role::normal) caption = 0;
    const float scale = std::max (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), w = tile.box.getWidth(), h = tile.box.getHeight(), pad = 18, over = caption < 0 ? 24.0f : 0.0f, under = caption > 0 ? kCaption - 6 : 0.0f;
    std::vector<float> state { scale, w, h, over, under, spacing, s.block->on ? 1.0f : 0.0f, chosen ? 1.0f : 0.0f, s.block->file.loaded ? 1.0f : 0.0f }; for (size_t i = 0; i < s.type->params.size(); ++i) state.push_back (s.block->param[i]); const auto words = u8 (s.block->file.title) + s.problem;
    auto& p = pictures[s.uid]; if (! p.image.isValid() || p.state != state || p.words != words)
    {
        const int iw = (int) std::ceil ((w + pad * 2) * scale), ih = (int) std::ceil ((h + pad * 2 + over + under) * scale); const auto box = Rectangle<float> (pad, pad + over, w, h); Image made (Image::ARGB, iw, ih, true, NativeImageType()); Graphics m (made); m.addTransform (AffineTransform::scale (scale));
        const auto label_ = box.expanded (std::min (pad - 1, spacing * 0.5f - 2), 0); if (caption > 0) paintCaption (m, label_.withTop (box.getBottom() + 9).withHeight (kCaption), s, false); else if (caption < 0) paintCaption (m, label_.withTop (box.getY() - 40).withHeight (34), s, true);
        DeviceArt::draw (m, box, s, chosen); p = { std::move (made), std::move (state), words };
    }
    const auto snap = [scale] (float v) { return std::round (v * scale) / scale; }; g.drawImageTransformed (p.image, AffineTransform::scale (1 / scale).translated (snap (tile.box.getX() + offset.x - pad), snap (tile.box.getY() + offset.y - pad - over)));
}

void ChainView::paint (Graphics& g)
{
    const float y = viewport.getCentreY();
    const auto io = [&] (Rectangle<float> b, const String& name, const String& what, bool selected, bool open, Colour ink, Colour lamp, float level)
    {
        if (! g.clipRegionIntersects (b.expanded (10).getSmallestIntegerContainer())) return; const bool meters = inMeter.isVisible(); if (selected) stage::glow (g, b, 14, colours::accent, 0.8f, 9); stage::body (g, b, 14, open ? stage::control : colours::panel, false, selected ? colours::accent : colours::line, 1.0f); if (selected) { g.setColour (colours::accent); g.drawRoundedRectangle (b.reduced (1), 14, 2); }
        if (! meters) ledBar (g, b.withTop (b.getBottom() - 13).withHeight (4).reduced (12, 0), lamp, level); const auto t = b.withTrimmedBottom (meters ? 14.0f : 8.0f);
        g.setColour (open ? Colours::white : colours::dim); g.setFont (text (13.5f, true)); fitText (g, name, t.withBottom (t.getCentreY() + 2).reduced (4, 0), Justification::centredBottom); g.setColour (ink); g.setFont (text (12)); fitText (g, what, t.withTop (t.getCentreY() + 3).reduced (4, 0), Justification::centredTop);
    };
    {
        const Graphics::ScopedSaveState save (g); g.reduceClipRegion (Rectangle<float>::leftTopRightBottom (inBox.getRight(), 0, outBox.getX(), (float) getHeight()).toNearestInt()); paintLight (g);
        for (int i = 0; i < (int) spare.size(); ++i) { const auto& b = spare[(size_t) i]; const bool over = i == hoverSpare && dragging < 0; stage::body (g, b, 12, colours::panel, false, over ? colours::accent : stage::hairline, over ? 0.88f : 0.45f); }
        paintWires (g); for (auto& f : forks) { g.setColour (colours::dim); g.setFont (text (12, true)); for (float ly : { f.top, f.bottom }) g.drawText (ly < y ? "A" : "B", Rectangle<float> (16, 16).withCentre ({ f.split.getCentreX() - 11, ly < y ? ly + 8 : ly - 8 }), Justification::centred); }
        for (int i = 0; i < (int) gaps.size(); ++i) if (dragging < 0 && dropAt < 0 && (spare.empty() || i + 1 < (int) gaps.size())) plus (g, gaps[(size_t) i].at, i == hoverGap ? 12.0f : isMouseOver() ? 7.0f : 5.0f, i == hoverGap);
        for (int i = 0; i < (int) spare.size(); ++i) plus (g, spare[(size_t) i].getCentre(), i == hoverSpare ? 13.0f : 9.0f, i == hoverSpare && dragging < 0);
        for (int i = 0; i < (int) tiles.size(); ++i) if (i != dragging) if (auto* s = rig.find (tiles[(size_t) i].uid))
        {
            const auto& t = tiles[(size_t) i]; bool above = false; for (auto& f : forks) above |= std::abs (t.box.getCentreY() - f.top) < 1; paintDevice (g, t, *s, {}, above ? -1 : 1);      // en la fila de arriba el rótulo va encima
            if (s->block->on && std::strcmp (s->type->id, "amp") == 0) { const auto cloth = DeviceArt::cloth (t.box, *s); shine (g, cloth, 3, { cloth.getCentreX(), cloth.getBottom() }, cloth.getWidth() * 0.6f, cloth.getHeight() * 0.9f, stage::mix (glow (*s->block), Colour (0xffffa045), 0.4f), 0.40f * levelOf (s->uid)); }      // las válvulas se avivan al tocar
            if (i == hoverTile && dragging < 0 && ! (selection.kind == Selection::Kind::block && selection.uid == t.uid)) { g.setColour (colours::dim); s->type->role == Role::normal ? g.drawRoundedRectangle (t.box.expanded (2.5f), t.box.getWidth() * 0.055f + 2.5f, 1.2f) : g.drawEllipse (Rectangle<float> (t.box.getWidth(), t.box.getWidth()).withCentre (t.box.getCentre()), 1.2f); }
        }
        if (tiles.empty()) { g.setColour (colours::dim); g.setFont (text (15)); g.drawText (u8 ("Pulsa un hueco para poner el primer bloque, o arrastra uno desde la biblioteca"), viewport.withTop (viewport.getBottom() - 24), Justification::centred); }

        if (dragging >= 0 && dragging < (int) tiles.size()) { const auto& b = tiles[(size_t) dragging].box; stage::body (g, b, 10, colours::deck, false, colours::line, 0.6f); }      // el sitio que deja libre
        if (dropAt >= 0) { const auto& q = gaps[(size_t) std::min (dropAt, (int) gaps.size() - 1)]; const auto bar = Rectangle<float> (4, viewport.getHeight() * (q.lane ? 0.42f : 0.8f)).withCentre (q.at); bloom (g, q.at, 46, bar.getHeight() * 0.6f, colours::accent, 0.45f); stage::glow (g, bar, 2, colours::accent, 1, 9); g.setColour (colours::accent); g.fillRoundedRectangle (bar, 2); }
        if (dragging >= 0 && dragging < (int) tiles.size()) if (auto* s = rig.find (tiles[(size_t) dragging].uid)) { g.setOpacity (0.9f); paintDevice (g, tiles[(size_t) dragging], *s, dragPos - grab - tiles[(size_t) dragging].box.getPosition(), 0); g.setOpacity (1.0f); }
    }
    static constexpr const char* inputs[] { "Entrada 1", "Entrada 2", "Entrada 1+2" }; auto& e = rig.engine; const auto heat = [] (float level) { return level > 0.97f ? stage::meterPeak : level > 0.86f ? stage::meterMid : stage::meterLow; };
    io (inBox, inputs[(size_t) std::clamp (e.inputChannel.load(), 0, 2)], e.inputEnabled ? "inicio" : "apagada", selection.kind == Selection::Kind::input, e.inputEnabled, e.inputEnabled ? colours::dim : stage::onDark (colours::danger), e.inputEnabled ? heat (inLevel) : colours::danger, e.inputEnabled ? inLevel : 1.0f);
    io (outBox, "Salida", e.outputMute ? "en silencio" : u8 ("estéreo"), selection.kind == Selection::Kind::output, ! e.outputMute, colours::dim, heat (outLevel), e.outputMute ? 0.0f : outLevel);
    if (content > viewport.getWidth() + 1) { const float w = viewport.getWidth() * viewport.getWidth() / content; g.setColour (colours::line); g.fillRoundedRectangle (viewport.getX() + (viewport.getWidth() - w) * scroll / (content - viewport.getWidth()), (float) getHeight() - 6, w, 3, 1.5f); }
    if (showsFocus (*this)) { g.setColour (colours::accent.withAlpha (0.5f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 12, 1); }
}

void ChainView::poll()
{
    auto& e = rig.engine; inMeter.set (e.inputPeak, e.inputClipped.exchange (false)); const bool lim = e.outputLimited.exchange (false); outL.set (e.outputPeakL, lim); outR.set (e.outputPeakR, lim);
    std::vector<float> now { (float) e.inputChannel, e.outputMute ? 1.0f : 0.0f, e.inputEnabled ? 1.0f : 0.0f };
    for (auto& s : rig.slots()) { now.push_back (s.block->on ? 1.0f : 0.0f); for (size_t i = 0; i < s.type->params.size(); ++i) now.push_back (s.block->param[i]); }
    bool changed = energise(); if (! calm()) for (auto& w : wires) if (w.level > 0.06f) { travel = std::fmod (travel + 6.5f, 104.0f); changed = true; break; }
    if (now != seen) { seen = std::move (now); drawnIn = inLevel; drawnOut = outLevel; repaint(); return; } if (! changed) return;
    // Lo que se mueve es el centro. Las cajas de los extremos solo se repintan cuando su luz cambia a la vista.
    repaint (Rectangle<float>::leftTopRightBottom (inBox.getRight(), 0, outBox.getX(), (float) getHeight()).getSmallestIntegerContainer());
    const auto lamp = [this] (Rectangle<float> b, float level, float& drawn) { if (std::abs (level - drawn) > 0.05f || (level < 0.01f && drawn > 0)) { drawn = level < 0.01f ? 0.0f : level; repaint (b.withTop (b.getBottom() - 22).getSmallestIntegerContainer()); } }; lamp (inBox, inLevel, drawnIn); lamp (outBox, outLevel, drawnOut);
}

void ChainView::mouseMove (const MouseEvent& e)
{
    const int at = tileAt (e.position); int gap = -1, free = -1;
    if (at < 0) for (int i = 0; i < (int) spare.size(); ++i) if (spare[(size_t) i].contains (e.position)) free = i;
    if (at < 0 && free < 0 && viewport.contains (e.position)) { const int near = gapNear (e.position); const auto& q = gaps[(size_t) near]; if (std::abs (q.at.x - e.position.x) < 22 && std::abs (q.at.y - e.position.y) < 50) gap = near; }
    if (gap != hoverGap || free != hoverSpare || at != hoverTile) { hoverGap = gap; hoverSpare = free; hoverTile = at; repaint(); }
    const auto* seen_ = at >= 0 ? rig.find (tiles[(size_t) at].uid) : nullptr; const auto from = seen_ != nullptr && seen_->type->role == Role::normal ? inspiration (*seen_->block) : String();
    tip = seen_ != nullptr ? (from.isNotEmpty() ? u8 (seen_->type->name) + u8 (" «") + deviceName (*seen_->block) + u8 ("», inspirado en ") + from : u8 (seen_->type->name)) + u8 (". Clic para editar, arrastra para mover") : gap >= 0 || free >= 0 ? u8 ("Agregar un bloque aquí") : String();
    setMouseCursor (at >= 0 || gap >= 0 || free >= 0 || inBox.contains (e.position) || outBox.contains (e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void ChainView::mouseDown (const MouseEvent& e)
{
    if (inBox.contains (e.position)) { change ({ Selection::Kind::input }); return; }
    if (outBox.contains (e.position)) { change ({ Selection::Kind::output }); return; }
    const int at = tileAt (e.position);
    if (at < 0)
    {
        if (hoverGap < 0 && hoverSpare < 0) { change ({}); return; }
        const auto gap = hoverSpare >= 0 ? gaps.back() : gaps[(size_t) std::min (hoverGap, (int) gaps.size() - 1)]; const SafePointer<ChainView> self (this);
        showAddMenu (*this, rig, gap.index, gap.lower, [self] (std::uint32_t uid) { if (self) self->change ({ Selection::Kind::block, uid }); });
        return;
    }
    const auto uid = tiles[(size_t) at].uid; auto* s = rig.find (uid); if (s == nullptr) return;
    if (e.mods.isPopupMenu()) { change ({ Selection::Kind::block, uid }); const SafePointer<ChainView> self (this); blockMenu (rig, uid, [self] (std::uint32_t c) { if (self) self->change ({ Selection::Kind::block, c }); }).showMenuAsync (PopupMenu::Options().withTargetComponent (*this).withMousePosition()); return; }
    if (DeviceArt::footswitch (tiles[(size_t) at].box, *s->type).contains (e.position)) { rig.pressBlock (uid); repaint(); return; }
    const auto old = tiles[(size_t) at].box; const auto held = (e.position - old.getPosition()) / Point<float> (old.getWidth(), old.getHeight());
    change ({ Selection::Kind::block, uid }); const auto now = boxOf (uid); grab = held * Point<float> (now.getWidth(), now.getHeight()); dragging = -2 - at;      // al abrirse el panel la cadena puede cambiar de tamaño; aún no se arrastra, solo se anota
}
void ChainView::mouseDrag (const MouseEvent& e)
{
    if (dragging <= -2 && e.getDistanceFromDragStart() > 6) dragging = -2 - dragging;
    if (dragging < 0) return;
    dragPos = e.position; dropAt = gapNear (e.position);
    if (e.position.x < viewport.getX() + 30) setScroll (scroll - 8); else if (e.position.x > viewport.getRight() - 30) setScroll (scroll + 8);
    repaint();
}
void ChainView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0 && dragging < (int) tiles.size() && isPositiveAndBelow (dropAt, (int) gaps.size()))
    {
        const auto uid = tiles[(size_t) dragging].uid; const auto gap = gaps[(size_t) dropAt]; const int to = gap.index > dragging ? gap.index - 1 : gap.index; dragging = -1; dropAt = -1; rig.moveBlock (uid, to, gap.lower);      // aparatos y cadena van en el mismo orden
    }
    dragging = -1; dropAt = -1; repaint();
}
void ChainView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { setScroll (scroll - (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 220); }

void ChainView::step (int dir)
{
    const int n = (int) tiles.size(); int at = -1; for (int i = 0; i < n; ++i) if (selection.kind == Selection::Kind::block && tiles[(size_t) i].uid == selection.uid) at = i;
    const int from = selection.kind == Selection::Kind::output ? n : at, to = std::clamp (from + dir, -1, n);
    change (to < 0 ? Selection { Selection::Kind::input } : to >= n ? Selection { Selection::Kind::output } : Selection { Selection::Kind::block, tiles[(size_t) to].uid });
}
bool ChainView::keyPressed (const KeyPress& k)
{
    const int n = (int) tiles.size(); int at = -1; for (int i = 0; i < n; ++i) if (selection.kind == Selection::Kind::block && tiles[(size_t) i].uid == selection.uid) at = i;
    const auto uid = at >= 0 ? tiles[(size_t) at].uid : 0;
    const int dir = k.isKeyCode (KeyPress::rightKey) ? 1 : k.isKeyCode (KeyPress::leftKey) ? -1 : 0;
    if (dir != 0 && k.getModifiers().isAltDown()) { if (uid != 0) rig.nudgeBlock (uid, dir); return true; }
    if (k.getModifiers().isAltDown() && (k.isKeyCode (KeyPress::upKey) || k.isKeyCode (KeyPress::downKey))) { if (uid != 0 && rig.section (at).first >= 0 && rig.find (uid)->type->role == Role::normal) rig.moveBlock (uid, at, k.isKeyCode (KeyPress::downKey)); return true; }
    if (dir != 0) { step (dir); return true; }
    if (uid == 0) return false;
    if (k == KeyPress::spaceKey) { rig.setOn (uid, ! rig.find (uid)->block->on); return true; }
    if (k == KeyPress::deleteKey) { rig.removeBlock (uid); return true; }
    return false;
}

void ChainView::itemDropped (const SourceDetails& d)
{
    const auto at = gaps[(size_t) (isPositiveAndBelow (dropAt, (int) gaps.size()) ? dropAt : (int) gaps.size() - 1)]; dropAt = -1; const auto what = d.description.toString();
    std::uint32_t uid = 0;
    if (what.startsWith ("tipo:")) uid = rig.addBlock (what.substring (5), at.index, {}, at.lower);
    else if (what.startsWith ("archivo:")) { dropFiles ({ File (what.substring (8)) }, d.localPosition.toInt()); return; }
    if (uid != 0) change ({ Selection::Kind::block, uid });
    repaint();
}

FileKind ChainView::kindAt (Point<int> where) const { const int at = tileAt (where.toFloat()); if (at >= 0) if (auto* s = rig.find (tiles[(size_t) at].uid)) return s->type->file; return FileKind::none; }

void ChainView::dropFiles (const Array<File>& files, Point<int> where)
{
    dropAt = -1; if (files.isEmpty()) return;
    auto kind = Rig::kindOf (files[0]); if (! kind) return;
    const int at = tileAt (where.toFloat()); if (*kind == FileKind::ir && kindAt (where) == FileKind::reference) kind = FileKind::reference;
    if (at >= 0) if (auto* s = rig.find (tiles[(size_t) at].uid); s != nullptr && s->type->file == *kind) { rig.setFile (s->uid, files[0]); change ({ Selection::Kind::block, s->uid }); return; }
    const auto gap = gaps[(size_t) gapNear (where.toFloat())];
    if (const auto uid = rig.addBlock (*kind == FileKind::nam ? "nam" : *kind == FileKind::reference ? "igualar" : "cabina", gap.index, files[0], gap.lower)) change ({ Selection::Kind::block, uid });
}
} // namespace gsc
