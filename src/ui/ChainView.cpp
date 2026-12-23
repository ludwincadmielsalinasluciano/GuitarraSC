#include "ChainView.h"

namespace gsc
{
using namespace juce;

static const char* groupName (Group g)
{
    switch (g) { case Group::dynamics: return "Dinámica"; case Group::gain: return "Ganancia"; case Group::amp: return "Amplificador"; case Group::cab: return "Cabina";
                 case Group::tone: return "Tono"; case Group::modulation: return "Modulación"; case Group::time: return "Tiempo"; case Group::pitch: return "Afinación"; }
    return "";
}

void showAddMenu (Component& near, Rig& rig, int position, std::function<void (std::uint32_t)> added)
{
    PopupMenu m; const auto& types = blockTypes();
    if (! rig.canAdd()) m.addItem (u8 ("La cadena ya tiene ") + String (kMaxBlocks) + u8 (" bloques, el máximo"), false, false, [] {});
    else for (auto group : { Group::gain, Group::amp, Group::cab, Group::dynamics, Group::tone, Group::modulation, Group::time, Group::pitch })
    {
        m.addSectionHeader (u8 (groupName (group)));
        for (auto& t : types) if (t.group == group)
        {
            PopupMenu::Item i (u8 (t.name)); i.action = [&rig, position, added, id = u8 (t.id)] { if (const auto uid = rig.addBlock (id, position)) added (uid); };
            auto icon = std::make_unique<DrawableRectangle>(); icon->setRectangle (Rectangle<float> (0, 0, 14, 14)); icon->setCornerSize ({ 3, 3 }); icon->setFill (enamel (t).brighter (0.15f)); i.image = std::move (icon);
            m.addItem (std::move (i));
        }
    }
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
    if (const auto* map = rig.mapping (uid, param)) m.addItem ("Quitar CC " + String (map->cc), [&rig, uid, param] { rig.forget (uid, param); });
}

PopupMenu blockMenu (Rig& rig, std::uint32_t uid, std::function<void (std::uint32_t)> select)
{
    PopupMenu m; auto* s = rig.find (uid); if (s == nullptr) return m;
    m.addItem (s->block->on ? "Apagar" : "Encender", [&rig, uid] { if (auto* x = rig.find (uid)) rig.setOn (uid, ! x->block->on); });
    m.addItem ("Duplicar", rig.canAdd(), false, [&rig, uid, select] { if (const auto c = rig.duplicateBlock (uid)) select (c); });
    m.addItem ("Quitar", [&rig, uid] { rig.removeBlock (uid); });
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

void ChainView::layout()
{
    auto r = getLocalBounds().toFloat().reduced (10, 14); const float io = 74;
    inBox = r.removeFromLeft (io); outBox = r.removeFromRight (io); viewport = r;
    const float h = std::min (r.getHeight() - 14, 176.0f), gap = 24;
    content = gap; for (auto& s : rig.slots()) content += DeviceArt::width (*s.type, h) + gap;
    // Si no cabe, primero se encogen los aparatos y solo después aparece el desplazamiento.
    const float scale = std::clamp (r.getWidth() / std::max (1.0f, content), 0.68f, 1.0f), hh = h * scale, gg = gap * std::max (scale, 0.8f);
    content = gg; for (auto& s : rig.slots()) content += DeviceArt::width (*s.type, hh) + gg;
    scroll = std::clamp (scroll, 0.0f, std::max (0.0f, content - r.getWidth()));
    float x = r.getX() + gg - scroll + std::max (0.0f, (r.getWidth() - content) * 0.5f); tiles.clear();
    for (auto& s : rig.slots()) { const float w = DeviceArt::width (*s.type, hh); tiles.push_back ({ s.uid, Rectangle<float> (x, r.getCentreY() - hh * 0.5f, w, hh) }); x += w + gg; }
    inMeter.setBounds (inBox.withSizeKeepingCentre (12, inBox.getHeight() - 62).translated (0, 6).toNearestInt());
    outL.setBounds (outBox.withSizeKeepingCentre (11, outBox.getHeight() - 62).translated (-8, 6).toNearestInt()); outR.setBounds (outL.getBounds().translated (16, 0));
}

float ChainView::gapX (int g) const
{
    if (tiles.empty()) return viewport.getCentreX();
    if (g <= 0) return tiles.front().box.getX() - 12; if (g >= (int) tiles.size()) return tiles.back().box.getRight() + 12;
    return 0.5f * (tiles[(size_t) g - 1].box.getRight() + tiles[(size_t) g].box.getX());
}
int ChainView::gapNear (float x) const { int best = 0; for (int i = 1; i <= (int) tiles.size(); ++i) if (std::abs (gapX (i) - x) < std::abs (gapX (best) - x)) best = i; return best; }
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
        const auto cable = [&] (float x1, float x2) { Path p; p.startNewSubPath (x1, y); const float sag = std::min (16.0f, 5 + (x2 - x1) * 0.12f); p.cubicTo (x1 + (x2 - x1) * 0.3f, y + sag, x1 + (x2 - x1) * 0.7f, y + sag, x2, y); g.setColour (Colours::black.withAlpha (0.5f)); g.strokePath (p, PathStrokeType (6), AffineTransform::translation (0, 2)); g.setColour (Colour (0xff4a4f57)); g.strokePath (p, PathStrokeType (4.2f)); };
        float x = inBox.getRight(); for (int i = 0; i < (int) tiles.size(); ++i) { cable (x, tiles[(size_t) i].box.getX()); x = tiles[(size_t) i].box.getRight(); } cable (x, outBox.getX());
        for (int i = 0; i < (int) tiles.size(); ++i) if (i != dragging) if (auto* s = rig.find (tiles[(size_t) i].uid)) DeviceArt::draw (g, tiles[(size_t) i].box, *s, selection.kind == Selection::Kind::block && selection.uid == s->uid);
        if (tiles.empty()) { g.setColour (colours::ivory); g.setFont (text (16)); g.drawText (u8 ("Haz clic aquí para agregar el primer bloque"), viewport, Justification::centred); }

        const int mark = dropAt >= 0 ? dropAt : -1;
        if (mark >= 0) { g.setColour (colours::lamp); g.fillRoundedRectangle (Rectangle<float> (5, viewport.getHeight() * 0.9f).withCentre ({ gapX (mark), y }), 2.5f); }
        else if (hoverGap >= 0 && dragging < 0) { const auto c = Rectangle<float> (26, 26).withCentre ({ gapX (hoverGap), y }); g.setColour (colours::lamp); g.fillEllipse (c); g.setColour (colours::deck); g.fillRect (Rectangle<float> (12, 2.4f).withCentre (c.getCentre())); g.fillRect (Rectangle<float> (2.4f, 12).withCentre (c.getCentre())); }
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
    if (at < 0 && viewport.contains (e.position)) { const int near = gapNear (e.position.x); if (std::abs (gapX (near) - e.position.x) < 26) gap = near; }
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
            const int gap = tiles.empty() ? 0 : hoverGap; const SafePointer<ChainView> self (this);
            showAddMenu (*this, rig, gap, [self] (std::uint32_t uid) { if (self) self->change ({ Selection::Kind::block, uid }); });
        }
        return;
    }
    const auto uid = tiles[(size_t) at].uid; auto* s = rig.find (uid); if (s == nullptr) return;
    if (e.mods.isPopupMenu()) { change ({ Selection::Kind::block, uid }); const SafePointer<ChainView> self (this); blockMenu (rig, uid, [self] (std::uint32_t c) { if (self) self->change ({ Selection::Kind::block, c }); }).showMenuAsync (PopupMenu::Options().withMousePosition()); return; }
    if (DeviceArt::footswitch (tiles[(size_t) at].box, *s->type).contains (e.position)) { rig.setOn (uid, ! s->block->on); repaint(); return; }
    change ({ Selection::Kind::block, uid }); grab = e.position - tiles[(size_t) at].box.getPosition(); dragging = -2 - at;      // aún no se arrastra: solo se anota
}
void ChainView::mouseDrag (const MouseEvent& e)
{
    if (dragging <= -2 && e.getDistanceFromDragStart() > 6) dragging = -2 - dragging;
    if (dragging < 0) return;
    dragPos = e.position; dropAt = gapNear (e.position.x);
    if (e.position.x < viewport.getX() + 30) setScroll (scroll - 8); else if (e.position.x > viewport.getRight() - 30) setScroll (scroll + 8);
    repaint();
}
void ChainView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0 && dragging < (int) tiles.size() && dropAt >= 0) { const auto uid = tiles[(size_t) dragging].uid; const int to = dropAt > dragging ? dropAt - 1 : dropAt; dragging = -1; dropAt = -1; rig.moveBlock (uid, to); }
    dragging = -1; dropAt = -1; repaint();
}
void ChainView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { setScroll (scroll - (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 220); }

bool ChainView::keyPressed (const KeyPress& k)
{
    const int n = (int) tiles.size(); int at = -1; for (int i = 0; i < n; ++i) if (selection.kind == Selection::Kind::block && tiles[(size_t) i].uid == selection.uid) at = i;
    const auto uid = at >= 0 ? tiles[(size_t) at].uid : 0;
    const int dir = k.isKeyCode (KeyPress::rightKey) ? 1 : k.isKeyCode (KeyPress::leftKey) ? -1 : 0;
    if (dir != 0 && k.getModifiers().isAltDown()) { if (uid != 0) rig.moveBlock (uid, at + dir); return true; }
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
    const int at = dropAt >= 0 ? dropAt : (int) tiles.size(); dropAt = -1; const auto what = d.description.toString();
    std::uint32_t uid = 0;
    if (what.startsWith ("tipo:")) uid = rig.addBlock (what.substring (5), at);
    else if (what.startsWith ("archivo:")) { dropFiles ({ File (what.substring (8)) }, d.localPosition.toInt()); return; }
    if (uid != 0) change ({ Selection::Kind::block, uid });
    repaint();
}

void ChainView::dropFiles (const Array<File>& files, Point<int> where)
{
    dropAt = -1; if (files.isEmpty()) return;
    const auto kind = Rig::kindOf (files[0]); if (! kind) return;
    const int at = tileAt (where.toFloat());
    if (at >= 0) if (auto* s = rig.find (tiles[(size_t) at].uid); s != nullptr && s->type->file == *kind) { rig.setFile (s->uid, files[0]); change ({ Selection::Kind::block, s->uid }); return; }
    if (const auto uid = rig.addBlock (*kind == FileKind::nam ? "nam" : "cabina", gapNear ((float) where.x), files[0])) change ({ Selection::Kind::block, uid });
}
} // namespace gsc
