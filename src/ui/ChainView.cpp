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
            PopupMenu::Item i (u8 (t.name)); i.action = [&rig, position, lower, added, id = u8 (t.id)] { if (const auto uid = rig.addBlock (id, position, {}, lower)) added (uid); };
            auto icon = std::make_unique<DrawableRectangle>(); icon->setRectangle (Rectangle<float> (0, 0, 14, 14)); icon->setCornerSize ({ 3, 3 }); icon->setFill (enamel (t).brighter (0.15f)); i.image = std::move (icon);
            m.addItem (std::move (i));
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
    PopupMenu feet; for (int i = 0; i < kFeet; ++i) { const auto* o = rig.onFoot (i); feet.addItem (String (i + 1) + (o != nullptr && o->uid != uid ? "  (" + u8 (o->type->name) + ")" : String()), true, s->foot == i, [&rig, uid, i] { rig.setFoot (uid, i); }); }
    feet.addSeparator(); feet.addItem ("Ninguno", true, s->foot < 0, [&rig, uid] { rig.setFoot (uid, -1); });
    m.addSeparator(); m.addSubMenu ("Pulsador de la pedalera", feet); m.addItem ("Igual en todas las escenas", true, s->fixed, [&rig, uid] { if (auto* x = rig.find (uid)) rig.setFixed (uid, ! x->fixed); });
    m.addSeparator(); addMidiItems (m, rig, uid, -1);
    return m;
}

ChainView::ChainView (Rig& r) : rig (r)
{
    setWantsKeyboardFocus (true); setTitle (u8 ("Cadena de señal")); setDescription (u8 ("Flechas para elegir, espacio para encender o apagar, Alt y flechas para mover, Suprimir para quitar"));
    for (auto* m : { &inMeter, &outL, &outR }) { m->setInterceptsMouseClicks (false, false); addAndMakeVisible (m); }
}

void ChainView::select (Selection s)
{
    selection = s;
    if (s.kind == Selection::Kind::block) for (auto& t : tiles) if (t.uid == s.uid)
    { if (t.box.getX() < viewport.getX() + 10) setScroll (scroll - (viewport.getX() + 24 - t.box.getX())); else if (t.box.getRight() > viewport.getRight() - 10) setScroll (scroll + t.box.getRight() - viewport.getRight() + 24); break; }
    repaint();
}
void ChainView::change (Selection s) { select (s); if (onSelect) onSelect (s); }
void ChainView::rebuild() { dragging = -1; layout(); repaint(); }
void ChainView::setScroll (float s) { scroll = std::clamp (s, 0.0f, std::max (0.0f, content - viewport.getWidth())); layout(); repaint(); }

// Coloca los aparatos a una escala dada y devuelve dónde acaba la fila.
float ChainView::place (float scale, float x)
{
    const auto& slots = rig.slots(); const int n = (int) slots.size(); tiles.clear(); gaps.clear(); forks.clear();
    const float gap = 24 * std::max (scale, 0.8f), cy = viewport.getCentreY(), tall = std::min (viewport.getHeight() - 14, 176.0f) * scale, low = std::min (viewport.getHeight() * 0.5f - 7, 126.0f) * scale;
    const auto type = [&] (int i) -> const BlockType& { return *slots[(size_t) i].type; };
    x += gap;
    for (int i = 0; i < n; ++i)
    {
        gaps.push_back ({ { x - gap * 0.5f, cy }, i, false, false });
        if (type (i).role != Role::split) { const float w = DeviceArt::width (type (i), tall); tiles.push_back ({ slots[(size_t) i].uid, { x, cy - tall * 0.5f, w, tall } }); x += w + gap; continue; }
        int end = i + 1; while (type (end).role != Role::join) ++end;          // la cadena siempre trae su pareja
        Fork f; const float node = DeviceArt::width (type (i), tall), nodeH = std::min (tall, 72.0f); f.top = cy - low * 0.5f - 5; f.bottom = cy + low * 0.5f + 5;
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

void ChainView::layout()
{
    auto r = getLocalBounds().toFloat().reduced (10, 14); const float io = 74;
    inBox = r.removeFromLeft (io); outBox = r.removeFromRight (io); viewport = r;
    // Si no cabe, primero se encogen los aparatos y solo después aparece el desplazamiento.
    const float scale = std::clamp (r.getWidth() / std::max (1.0f, place (1.0f, 0)), 0.68f, 1.0f); content = place (scale, 0);
    scroll = std::clamp (scroll, 0.0f, std::max (0.0f, content - r.getWidth()));
    place (scale, r.getX() - scroll + std::max (0.0f, (r.getWidth() - content) * 0.5f));
    inMeter.setBounds (inBox.withSizeKeepingCentre (12, inBox.getHeight() - 62).translated (0, 6).toNearestInt());
    outL.setBounds (outBox.withSizeKeepingCentre (11, outBox.getHeight() - 62).translated (-8, 6).toNearestInt()); outR.setBounds (outL.getBounds().translated (16, 0));
}

int ChainView::gapNear (Point<float> p) const
{
    const auto far = [&] (const Gap& g) { return std::abs (g.at.x - p.x) + (g.lane ? std::abs (g.at.y - p.y) * 0.8f : 0.0f); };
    int best = 0; for (int i = 1; i < (int) gaps.size(); ++i) if (far (gaps[(size_t) i]) < far (gaps[(size_t) best])) best = i; return best;
}
int ChainView::tileAt (Point<float> p) const { if (viewport.contains (p)) for (int i = 0; i < (int) tiles.size(); ++i) if (tiles[(size_t) i].box.contains (p)) return i; return -1; }

void ChainView::paint (Graphics& g)
{
    g.fillAll (colours::deck);
    // Rieles de la pedalera.
    const float railH = (float) getHeight() / 9.0f;
    for (int i = 0; i < 5; ++i) { const auto rail = Rectangle<float> (0, railH * (0.4f + 1.84f * (float) i), (float) getWidth(), railH * 0.92f); g.setGradientFill (ColourGradient (colours::rail.brighter (0.05f), 0, rail.getY(), colours::rail.darker (0.35f), 0, rail.getBottom(), false)); g.fillRect (rail); }

    const float y = viewport.getCentreY();
    const auto io = [&] (Rectangle<float> b, const String& name, bool selected)
    {
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (b.translated (0, 3), 6); g.setColour (colours::panel); g.fillRoundedRectangle (b, 6);
        if (selected) { g.setColour (colours::lamp); g.drawRoundedRectangle (b.reduced (1), 6, 2); }
        g.setColour (colours::ivory); g.setFont (label (14.0f, true)); g.drawText (name, b.withHeight (28), Justification::centred);
    };
    {
        const Graphics::ScopedSaveState save (g); g.reduceClipRegion (Rectangle<float>::leftTopRightBottom (inBox.getRight(), 0, outBox.getX(), (float) getHeight()).toNearestInt());
        // Cables entre aparatos.
        const auto cable = [&] (Point<float> from, Point<float> to) { Path p; p.startNewSubPath (from); const float d = to.x - from.x, sag = std::abs (to.y - from.y) > 4 ? 0.0f : std::min (16.0f, 5 + d * 0.12f); p.cubicTo (from.x + d * 0.4f, from.y + sag, from.x + d * 0.6f, to.y + sag, to.x, to.y); g.setColour (Colours::black.withAlpha (0.5f)); g.strokePath (p, PathStrokeType (6), AffineTransform::translation (0, 2)); g.setColour (Colour (0xff4a4f57)); g.strokePath (p, PathStrokeType (4.2f)); };
        const auto left = [] (Rectangle<float> r) { return Point<float> (r.getX(), r.getCentreY()); }; const auto right = [] (Rectangle<float> r) { return Point<float> (r.getRight(), r.getCentreY()); };
        Point<float> from (inBox.getRight(), y); size_t next = 0;
        for (size_t i = 0; i < tiles.size(); ++i)
        {
            if (next < forks.size() && tiles[i].box == forks[next].split)
            {
                const auto& f = forks[next++]; cable (from, left (f.split));
                for (int lane = 0; lane < 2; ++lane)
                {
                    const auto& boxes = lane == 0 ? f.a : f.b; const float ly = lane == 0 ? f.top : f.bottom; auto at = right (f.split); if (boxes.empty()) { const Point<float> mid ((f.split.getRight() + f.join.getX()) * 0.5f, ly); cable (at, mid); at = mid; }
                    for (auto& b : boxes) { cable (at, left (b)); at = right (b); } cable (at, left (f.join));
                    g.setColour (colours::dim); g.setFont (label (13, true)); g.drawText (lane == 0 ? "A" : "B", Rectangle<float> (16, 16).withCentre ({ f.split.getCentreX(), lane == 0 ? f.split.getY() - 11 : f.split.getBottom() + 11 }), Justification::centred);
                }
                from = right (f.join); i += f.a.size() + f.b.size() + 1; continue;
            }
            cable (from, left (tiles[i].box)); from = right (tiles[i].box);
        }
        cable (from, { outBox.getX(), y });
        for (int i = 0; i < (int) tiles.size(); ++i) if (i != dragging) if (auto* s = rig.find (tiles[(size_t) i].uid)) DeviceArt::draw (g, tiles[(size_t) i].box, *s, selection.kind == Selection::Kind::block && selection.uid == s->uid);
        if (tiles.empty()) { g.setColour (colours::ivory); g.setFont (text (16)); g.drawText (u8 ("Haz clic aquí para agregar el primer bloque"), viewport, Justification::centred); }

        const int mark = dropAt >= 0 ? dropAt : -1;
        if (mark >= 0) { g.setColour (colours::lamp); const auto& q = gaps[(size_t) std::min (mark, (int) gaps.size() - 1)]; g.fillRoundedRectangle (Rectangle<float> (5, viewport.getHeight() * (q.lane ? 0.42f : 0.9f)).withCentre (q.at), 2.5f); }
        else if (hoverGap >= 0 && hoverGap < (int) gaps.size() && dragging < 0) { const auto c = Rectangle<float> (26, 26).withCentre (gaps[(size_t) hoverGap].at); g.setColour (colours::lamp); g.fillEllipse (c); g.setColour (colours::deck); g.fillRect (Rectangle<float> (12, 2.4f).withCentre (c.getCentre())); g.fillRect (Rectangle<float> (2.4f, 12).withCentre (c.getCentre())); }
        if (dragging >= 0 && dragging < (int) tiles.size()) if (auto* s = rig.find (tiles[(size_t) dragging].uid)) { g.beginTransparencyLayer (0.88f); DeviceArt::draw (g, tiles[(size_t) dragging].box.withPosition (dragPos - grab), *s, true); g.endTransparencyLayer(); }
    }
    io (inBox, "Entrada", selection.kind == Selection::Kind::input); io (outBox, "Salida", selection.kind == Selection::Kind::output);
    g.setFont (label (13.0f)); g.setColour (rig.engine.inputEnabled ? colours::dim : colours::danger);
    g.drawText (rig.engine.inputEnabled ? formatValue ({ "", "", -24, 24, 0, Unit::dB }, rig.engine.inputGainDb) : String ("Apagada"), inBox.withTop (inBox.getBottom() - 26), Justification::centred);
    g.setColour (colours::dim); g.drawText (formatValue ({ "", "", -40, 12, 0, Unit::dB }, rig.engine.outputGainDb), outBox.withTop (outBox.getBottom() - 26), Justification::centred);
    if (content > viewport.getWidth() + 1) { const float w = viewport.getWidth() * viewport.getWidth() / content; g.setColour (colours::faint); g.fillRoundedRectangle (viewport.getX() + (viewport.getWidth() - w) * scroll / (content - viewport.getWidth()), (float) getHeight() - 7, w, 3, 1.5f); }
    if (hasKeyboardFocus (true)) { g.setColour (colours::lamp.withAlpha (0.6f)); g.drawRect (getLocalBounds(), 1); }
}

void ChainView::poll()
{
    auto& e = rig.engine; inMeter.set (e.inputPeak, e.inputClipped.exchange (false)); const bool lim = e.outputLimited.exchange (false); outL.set (e.outputPeakL, lim); outR.set (e.outputPeakR, lim);
    std::vector<float> now { e.inputGainDb, e.outputGainDb, e.inputEnabled ? 1.0f : 0.0f };
    for (auto& s : rig.slots()) { now.push_back (s.block->on ? 1.0f : 0.0f); for (size_t i = 0; i < s.type->params.size(); ++i) now.push_back (s.block->param[i]); }
    if (now != seen) { seen = std::move (now); repaint(); }
}

void ChainView::mouseMove (const MouseEvent& e)
{
    const int at = tileAt (e.position); int gap = -1;
    if (at < 0 && viewport.contains (e.position)) { const int near = gapNear (e.position); const auto& q = gaps[(size_t) near]; if (std::abs (q.at.x - e.position.x) < 26 && (! q.lane || std::abs (q.at.y - e.position.y) < 50)) gap = near; }
    if (gap != hoverGap) { hoverGap = gap; repaint(); }
    tip = at >= 0 && rig.find (tiles[(size_t) at].uid) != nullptr ? u8 (rig.find (tiles[(size_t) at].uid)->type->name) + u8 (": clic para editar, arrastra para mover") : gap >= 0 ? u8 ("Agregar un bloque aquí") : String();
    setMouseCursor (at >= 0 || gap >= 0 || inBox.contains (e.position) || outBox.contains (e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void ChainView::mouseDown (const MouseEvent& e)
{
    if (inBox.contains (e.position)) { change ({ Selection::Kind::input }); return; }
    if (outBox.contains (e.position)) { change ({ Selection::Kind::output }); return; }
    const int at = tileAt (e.position);
    if (at < 0)
    {
        if (tiles.empty() || hoverGap >= 0)
        {
            const auto gap = gaps[(size_t) (tiles.empty() ? 0 : std::min (hoverGap, (int) gaps.size() - 1))]; const SafePointer<ChainView> self (this);
            showAddMenu (*this, rig, gap.index, gap.lower, [self] (std::uint32_t uid) { if (self) self->change ({ Selection::Kind::block, uid }); });
        }
        return;
    }
    const auto uid = tiles[(size_t) at].uid; auto* s = rig.find (uid); if (s == nullptr) return;
    if (e.mods.isPopupMenu()) { change ({ Selection::Kind::block, uid }); const SafePointer<ChainView> self (this); blockMenu (rig, uid, [self] (std::uint32_t c) { if (self) self->change ({ Selection::Kind::block, c }); }).showMenuAsync (PopupMenu::Options().withMousePosition()); return; }
    if (DeviceArt::footswitch (tiles[(size_t) at].box, *s->type).contains (e.position)) { rig.pressBlock (uid); repaint(); return; }
    change ({ Selection::Kind::block, uid }); grab = e.position - tiles[(size_t) at].box.getPosition(); dragging = -2 - at;      // aún no se arrastra: solo se anota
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

bool ChainView::keyPressed (const KeyPress& k)
{
    const int n = (int) tiles.size(); int at = -1; for (int i = 0; i < n; ++i) if (selection.kind == Selection::Kind::block && tiles[(size_t) i].uid == selection.uid) at = i;
    const auto uid = at >= 0 ? tiles[(size_t) at].uid : 0;
    const int dir = k.isKeyCode (KeyPress::rightKey) ? 1 : k.isKeyCode (KeyPress::leftKey) ? -1 : 0;
    if (dir != 0 && k.getModifiers().isAltDown()) { if (uid != 0) rig.nudgeBlock (uid, dir); return true; }
    if (k.getModifiers().isAltDown() && (k.isKeyCode (KeyPress::upKey) || k.isKeyCode (KeyPress::downKey))) { if (uid != 0 && rig.section (at).first >= 0 && rig.find (uid)->type->role == Role::normal) rig.moveBlock (uid, at, k.isKeyCode (KeyPress::downKey)); return true; }
    if (dir != 0)
    {
        const int from = selection.kind == Selection::Kind::input ? -1 : selection.kind == Selection::Kind::output ? n : at, to = std::clamp (from + dir, -1, n);
        change (to < 0 ? Selection { Selection::Kind::input } : to >= n ? Selection { Selection::Kind::output } : Selection { Selection::Kind::block, tiles[(size_t) to].uid }); return true;
    }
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
