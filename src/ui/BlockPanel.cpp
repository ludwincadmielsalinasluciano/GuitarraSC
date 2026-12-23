#include "BlockPanel.h"
#include "dsp/Blocks.h"

namespace gsc
{
using namespace juce;

// ----------------------------------------------------------------------------------- Curva
const std::array<CurveView::Node, 6>& CurveView::nodes()
{
    static const std::array<Node, 6> n { { { "corte_bajo", nullptr, nullptr, 0xffa19d92 }, { "f1", "g1", nullptr, 0xffd9b23c }, { "f2", "g2", "q2", 0xffd8692b }, { "f3", "g3", "q3", 0xff63c98a }, { "f4", "g4", nullptr, 0xff5fb2e0 }, { "corte_alto", nullptr, nullptr, 0xffa19d92 } } };
    return n;
}
CurveView::CurveView (Rig& r, std::uint32_t u) : rig (r), uid (u)
{
    auto* s = rig.find (uid); editable = s != nullptr && std::strcmp (s->type->id, "eq") == 0; centred = editable || (s != nullptr && s->type->file == FileKind::reference); range = editable ? 18.0f : 24.0f;
    for (int i = 0; i < 160; ++i) hz.push_back (20.0f * std::pow (1000.0f, (float) i / 159));
    setTitle ("Curva de respuesta"); if (editable) setTooltip (u8 ("Arrastra los puntos. Rueda del ratón: ancho. Doble clic: volver a cero"));
}
int CurveView::id (const char* n) const { auto* s = rig.find (uid); return s != nullptr && n != nullptr ? s->type->indexOf (n) : -1; }
float CurveView::xOf (float f) const { return (float) getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
float CurveView::hzOf (float x) const { return 20.0f * std::pow (1000.0f, x / (float) std::max (1, getWidth())); }
float CurveView::yOf (float db) const { return (float) getHeight() * (0.5f - 0.5f * db / range); }
float CurveView::dbOf (float y) const { return range * (1.0f - 2.0f * y / (float) std::max (1, getHeight())); }
Point<float> CurveView::position (const Node& n) const
{
    auto* s = rig.find (uid); if (s == nullptr) return {};
    return { std::clamp (xOf (s->block->param[(size_t) id (n.freq)]), 8.0f, (float) getWidth() - 8), n.gain != nullptr ? yOf (s->block->param[(size_t) id (n.gain)]) : yOf (0) };
}
int CurveView::nodeAt (Point<float> p) const { int best = -1; float d = 18; if (editable) for (int i = 0; i < 6; ++i) if (const float e = position (nodes()[(size_t) i]).getDistanceFrom (p); e < d) { d = e; best = i; } return best; }
void CurveView::poll()
{
    auto* s = rig.find (uid); if (s == nullptr) return;
    std::vector<float> now; for (size_t i = 0; i < s->type->params.size(); ++i) now.push_back (s->block->param[i]);
    if (s->block->spectra (spectra)) for (auto* v : { &spectra.mine, &spectra.reference }) { now.push_back ((float) v->size()); now.insert (now.end(), v->begin(), v->end()); }
    if (now != seen) { seen = std::move (now); s->block->response (hz, gain); repaint(); }
}
void CurveView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); g.setColour (Colour (0xff101317)); g.fillRoundedRectangle (r, 5);
    g.setFont (label (11.5f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) { const float x = xOf (f); g.setColour (Colours::white.withAlpha (0.07f)); g.fillRect (x, 0.0f, 1.0f, r.getHeight()); g.setColour (colours::faint); g.drawText (f >= 1000 ? String (roundToInt (f / 1000)) + "k" : String (roundToInt (f)), Rectangle<float> (x + 3, r.getBottom() - 16, 40, 14), Justification::centredLeft); }
    for (float d = -range + 6; d < range; d += 6) { g.setColour (Colours::white.withAlpha (d == 0 ? 0.18f : 0.06f)); g.fillRect (0.0f, yOf (d), r.getWidth(), 1.0f); }
    if (gain.size() != hz.size()) return;
    Path p; for (size_t i = 0; i < hz.size(); ++i) { const Point<float> q (xOf (hz[i]), std::clamp (yOf (gainToDb (gain[i])), 1.0f, r.getHeight() - 1)); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
    auto fill = p; fill.lineTo (r.getRight(), centred ? yOf (0) : r.getBottom()); fill.lineTo (0, centred ? yOf (0) : r.getBottom()); fill.closeSubPath();
    g.setColour (colours::lamp.withAlpha (0.13f)); g.fillPath (fill); g.setColour (colours::lamp); g.strokePath (p, PathStrokeType (2));
    if (! spectra.hz.empty())
    {
        float x = 10; const auto line = [&] (const std::vector<float>& db, Colour c, const char* name)
        {
            if (db.size() == spectra.hz.size()) { Path q; for (size_t i = 0; i < db.size(); ++i) { const Point<float> at (xOf (spectra.hz[i]), std::clamp (yOf (db[i]), 1.0f, r.getHeight() - 1)); if (i == 0) q.startNewSubPath (at); else q.lineTo (at); } g.setColour (c.withAlpha (0.9f)); g.strokePath (q, PathStrokeType (1.5f)); }
            const auto label_ = u8 (name); g.setFont (label (12.5f, true)); const float w = GlyphArrangement::getStringWidth (label (12.5f, true), label_); g.setColour (c); g.fillRect (x, 12.0f, 10.0f, 2.5f); g.drawText (label_, Rectangle<float> (x + 14, 5, w + 6, 16), Justification::centredLeft); x += w + 30;
        };
        line (spectra.mine, Colour (0xff5fb2e0), "Tu sonido"); line (spectra.reference, colours::good, "Referencia"); line ({}, colours::lamp, "Corrección");
    }
    if (editable) for (int i = 0; i < 6; ++i)
    {
        const auto& n = nodes()[(size_t) i]; const auto c = position (n); const float d = i == active ? 17.0f : 13.0f;
        g.setColour (Colour (n.colour)); if (n.gain != nullptr) g.fillEllipse (Rectangle<float> (d, d).withCentre (c)); else g.fillRoundedRectangle (Rectangle<float> (6, d + 5).withCentre (c), 2);
        g.setColour (Colours::black.withAlpha (0.5f)); if (n.gain != nullptr) g.drawEllipse (Rectangle<float> (d, d).withCentre (c), 1.2f);
    }
}
void CurveView::mouseMove (const MouseEvent& e) { const int n = nodeAt (e.position); if (n != active) { active = n; repaint(); } setMouseCursor (n >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor); }
void CurveView::mouseDown (const MouseEvent& e) { active = nodeAt (e.position); repaint(); }
void CurveView::mouseDrag (const MouseEvent& e)
{
    if (active < 0) return; const auto& n = nodes()[(size_t) active];
    rig.setParam (uid, id (n.freq), hzOf (e.position.x)); if (n.gain != nullptr) rig.setParam (uid, id (n.gain), dbOf (e.position.y)); poll();
}
void CurveView::mouseDoubleClick (const MouseEvent& e) { const int n = nodeAt (e.position); if (n < 0) return; const auto& node = nodes()[(size_t) n]; if (auto* s = rig.find (uid)) { const int i = id (node.gain != nullptr ? node.gain : node.freq); rig.setParam (uid, i, s->type->params[(size_t) i].def); poll(); } }
void CurveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { const int n = nodeAt (e.position); if (n < 0 || nodes()[(size_t) n].q == nullptr) return; if (auto* s = rig.find (uid)) { const int i = id (nodes()[(size_t) n].q); rig.setParam (uid, i, s->block->param[(size_t) i] * std::pow (2.0f, w.deltaY * 1.5f)); poll(); } }

// ----------------------------------------------------------------------------------- Panel
BlockPanel::BlockPanel (Rig& r, bool alone) : rig (r), standalone (alone) {}

void BlockPanel::clear() { knobs.clear(); choices.clear(); switches.clear(); buttons.clear(); curve.reset(); power.reset(); remove.reset(); copy.reset(); filePick.reset(); filePrev.reset(); fileNext.reset(); reduction.reset(); shownBlock.reset(); role = Role::normal; status = false; fileLine = warning = {}; amp = false; }

Binding BlockPanel::bindParam (std::uint32_t uid, int i)
{
    return { [this, uid, i] { auto* s = rig.find (uid); return s != nullptr ? s->block->param[(size_t) i].load() : 0.0f; }, [this, uid, i] (float v) { rig.setParam (uid, i, v); },
             [this, uid, i] (Component& c) { PopupMenu m; if (auto* s = rig.find (uid)) m.addItem ("Volver a " + formatValue (s->type->params[(size_t) i], s->type->params[(size_t) i].def), [this, uid, i, d = s->type->params[(size_t) i].def] { rig.setParam (uid, i, d); }); addMidiItems (m, rig, uid, i); m.showMenuAsync (PopupMenu::Options().withTargetComponent (c)); },
             [this, uid, i] { const auto* m = rig.mapping (uid, i); return m != nullptr ? m->cc : -1; }, {} };
}
Binding BlockPanel::bindAtomic (std::atomic<float>& a) { return { [&a] { return a.load(); }, [&a] (float v) { a = v; }, {}, {}, {} }; }
void BlockPanel::addKnob (const ParamInfo& p, Binding b) { addAndMakeVisible (knobs.add (new ParamKnob (p, std::move (b), ink, cap))); }

void BlockPanel::show (Selection s)
{
    selection = s; clear();
    if (s.kind == Selection::Kind::input) buildInput();
    else if (s.kind == Selection::Kind::output) buildOutput();
    else if (auto* slot = s.kind == Selection::Kind::block ? rig.find (s.uid) : nullptr) buildBlock (*slot);
    else { selection = {}; title = {}; subtitle = {}; }
    resized(); repaint();
}

void BlockPanel::buildBlock (Slot& slot)
{
    const auto& t = *slot.type; const auto uid = slot.uid; shownBlock = slot.block; title = u8 (t.name); subtitle = u8 (t.description);
    amp = std::strcmp (t.id, "amp") == 0; face = enamel (t); if (amp) face = Colour (0xff3b3631); if (t.group == Group::cab) face = Colour (0xff3a332b);
    const bool light = face.getPerceivedBrightness() > 0.55f; ink = light ? Colour (0xff1c1a17) : colours::ivory; cap = light ? Colour (0xff2b2925) : Colour (0xff1c1d21);

    role = t.role; status = slot.block->status().empty() == false;
    power = std::make_unique<BarButton> (powerText (slot.block->on), role == Role::join ? u8 ("Con los dos caminos o solo con el A") : u8 ("Enciende o apaga el bloque")); power->setToggleState (slot.block->on, dontSendNotification);
    power->onClick = [this, uid] { if (auto* x = rig.find (uid)) rig.setOn (uid, ! x->block->on); poll(); }; addAndMakeVisible (*power); if (role == Role::split) power.reset();
    copy = std::make_unique<BarButton> ("Duplicar"); copy->quiet = true; copy->onClick = [this, uid] { rig.duplicateBlock (uid); }; addAndMakeVisible (*copy); if (role != Role::normal) copy.reset();
    remove = std::make_unique<BarButton> (role == Role::normal ? "Quitar" : "Quitar caminos"); remove->quiet = true; remove->onClick = [this, uid] { const auto id = uid; MessageManager::callAsync ([safe = SafePointer<BlockPanel> (this), id] { if (safe) safe->rig.removeBlock (id); }); }; addAndMakeVisible (*remove);

    if (t.file != FileKind::none)
    {
        const auto& f = slot.block->file;
        fileLine = f.loaded ? u8 (f.detail) + (t.file == FileKind::nam ? u8 (" · ") + String (f.modelRate / 1000.0, 1) + " kHz" + (f.calibrated ? u8 (" · con calibración") : String()) : String()) : t.file == FileKind::nam ? u8 ("Arrastra un archivo .nam o elígelo de tu biblioteca. Sin captura, la señal pasa intacta.") : t.file == FileKind::reference ? String() : u8 ("Cabina incluida. Arrastra un WAV para usar tu propia respuesta.");
        if (slot.problem.isNotEmpty()) { warning = slot.problem; status = false; }
        else if (f.includesCab) for (auto& other : rig.slots()) if (other.type->group == Group::cab && other.block->on) { warning = u8 ("Esta captura ya incluye cabina. Apaga el bloque Cabina para no filtrar dos veces."); break; }
        filePick = std::make_unique<BarButton> (f.loaded ? u8 (f.title) : t.file == FileKind::nam ? u8 ("Elegir captura") : t.file == FileKind::reference ? u8 ("Elegir grabación") : u8 ("Elegir IR")); filePick->onClick = [this] { chooseFile(); }; addAndMakeVisible (*filePick);
        filePrev = std::make_unique<BarButton> (u8 ("‹"), "Archivo anterior de la biblioteca"); fileNext = std::make_unique<BarButton> (u8 ("›"), "Archivo siguiente de la biblioteca"); filePrev->size = fileNext->size = 20;
        filePrev->onClick = [this] { stepFile (-1); }; fileNext->onClick = [this] { stepFile (1); }; addAndMakeVisible (*filePrev); addAndMakeVisible (*fileNext);
    }
    if (status) warning = u8 (slot.block->status());
    if (std::strcmp (t.id, "eq") == 0 || t.group == Group::cab || t.file == FileKind::reference) { curve = std::make_unique<CurveView> (rig, uid); addAndMakeVisible (*curve); }
    if (std::strcmp (t.id, "compresor") == 0) { reduction = std::make_unique<Meter>(); reduction->horizontal = true; addAndMakeVisible (*reduction); }

    for (int i = 0; i < (int) t.params.size(); ++i)
    {
        const auto& p = t.params[(size_t) i];
        if (p.unit == Unit::choice) { if (t.group == Group::cab && slot.block->file.loaded) continue; addAndMakeVisible (choices.add (new ChoiceRow (p, bindParam (uid, i), ink))); }
        else if (p.unit == Unit::toggle) addAndMakeVisible (switches.add (new Switch (u8 (p.name), bindParam (uid, i), ink)));
        else
        {
            auto b = bindParam (uid, i);
            const bool time = std::strcmp (p.id, "tiempo") == 0;
            if (const int figure = t.indexOf ("figura"); figure >= 0 && (time || std::strcmp (p.id, "velocidad") == 0))         // con figura manda el tempo
                b.ruled = [this, uid, i, figure, time] { auto* s = rig.find (uid); const int f = s != nullptr ? roundToInt (s->block->param[(size_t) figure].load()) : 0; if (f == 0) return String(); const float ms = delayFigureMs (f, (float) rig.bpm()); return formatValue (s->type->params[(size_t) i], time ? ms : 1000.0f / ms); };
            addKnob (p, std::move (b));
        }
    }
}

void BlockPanel::buildInput()
{
    auto& e = rig.engine; title = "Entrada"; face = colours::panel; ink = colours::ivory; cap = Colour (0xff3a3f47);
    subtitle = u8 ("Vale para todos los presets. Toca fuerte y busca que el medidor quede en verde o ámbar, sin llegar al rojo.");
    ParamInfo channel { "canal", "Canal", 0, 2, 0, Unit::choice, 0, { "Entrada 1", "Entrada 2", "Estéreo" } };
    addAndMakeVisible (choices.add (new ChoiceRow (channel, { [&e] { return (float) e.inputChannel.load(); }, [&e] (float v) { e.inputChannel = (int) v; }, {}, {}, {} }, ink)));
    if (standalone) addAndMakeVisible (switches.add (new Switch (u8 ("Entrada activada"), { [&e] { return e.inputEnabled ? 1.0f : 0.0f; }, [&e] (float v) { e.inputEnabled = v > 0.5f; }, {}, {}, {} }, ink)));
    addAndMakeVisible (switches.add (new Switch (u8 ("Puerta de ruido"), { [&e] { return e.gateOn ? 1.0f : 0.0f; }, [&e] (float v) { e.gateOn = v > 0.5f; }, {}, {}, {} }, ink)));
    addKnob ({ "g", "Ganancia", -24, 24, 0, Unit::dB }, bindAtomic (e.inputGainDb)); addKnob ({ "u", "Umbral puerta", -90, -20, -62, Unit::dB }, bindAtomic (e.gateThresholdDb));
    addKnob ({ "r", "Cierre puerta", 10, 600, 90, Unit::ms, 120 }, bindAtomic (e.gateReleaseMs)); addKnob ({ "n", "Nivel interfaz", 0, 24, 12, Unit::dBu }, bindAtomic (e.interfaceDbu));
    warning = u8 ("Nivel interfaz: el máximo de entrada en dBu que indica el manual de tu interfaz. Si no lo sabes, deja 12.");
    if (standalone) { auto* b = buttons.add (new BarButton ("Configurar audio")); b->onClick = [this] { if (onOpenAudio) onOpenAudio(); }; addAndMakeVisible (b); }
}

void BlockPanel::buildOutput()
{
    auto& e = rig.engine; title = "Salida"; face = colours::panel; ink = colours::ivory; cap = Colour (0xff3a3f47);
    subtitle = u8 ("El volumen general vale para todos los presets. El del preset se guarda con él.");
    addKnob ({ "s", "Volumen general", -40, 12, 0, Unit::dB }, bindAtomic (e.outputGainDb));
    addKnob ({ "p", "Volumen del preset", -24, 12, 0, Unit::dB }, { [this] { return rig.presetLevelDb(); }, [this] (float v) { rig.setPresetLevelDb (v); }, {}, {}, {} });
    addAndMakeVisible (switches.add (new Switch (u8 ("Protección contra picos"), { [&e] { return e.limiterOn ? 1.0f : 0.0f; }, [&e] (float v) { e.limiterOn = v > 0.5f; }, {}, {}, {} }, ink)));
    if (standalone) { auto* b = buttons.add (new BarButton ("Abrir grabaciones")); b->onClick = [this] { rig.libraryFolder().getChildFile ("Grabaciones").startAsProcess(); }; addAndMakeVisible (b); }
}

void BlockPanel::chooseFile()
{
    auto* s = rig.find (selection.uid); if (s == nullptr) return; const auto kind = s->type->file; const auto uid = s->uid;
    PopupMenu m; const auto files = rig.files (kind);
    std::map<String, PopupMenu> folders;
    for (auto& f : files)
    {
        const auto dir = f.getParentDirectory(); auto& menu = dir == rig.folder (kind) ? m : folders[dir.getRelativePathFrom (rig.folder (kind))];
        menu.addItem (f.getFileNameWithoutExtension(), true, rig.resolve (s->file) == f, [this, uid, f] { rig.setFile (uid, f); });
    }
    for (auto& [name, menu] : folders) m.addSubMenu (name, menu);
    if (files.isEmpty()) m.addItem (kind == FileKind::nam ? u8 ("Tu biblioteca NAM está vacía") : kind == FileKind::reference ? u8 ("Aún no has agregado grabaciones") : u8 ("Tu biblioteca de IR está vacía"), false, false, [] {});
    m.addSeparator();
    m.addItem (u8 ("Buscar en el equipo…"), [this, uid, kind]
    {
        chooser = std::make_unique<FileChooser> (kind == FileKind::nam ? "Elige una captura" : kind == FileKind::reference ? u8 ("Elige una grabación") : String ("Elige una respuesta de cabina"), File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), kind == FileKind::nam ? "*.nam" : kind == FileKind::reference ? "*.wav;*.aif;*.aiff;*.flac;*.mp3" : "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, uid, kind] (const FileChooser& c) { if (c.getResult() == File()) return; Array<File> got; rig.importFiles ({ c.getResult().getFullPathName() }, &got, kind == FileKind::reference ? kind : FileKind::ir); if (! got.isEmpty()) rig.setFile (uid, got[0]); });
    });
    if (s->file.isNotEmpty()) m.addItem ("Quitar archivo", [this, uid] { rig.setFile (uid, {}); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (*filePick));
}
void BlockPanel::stepFile (int d)
{
    auto* s = rig.find (selection.uid); if (s == nullptr) return; const auto files = rig.files (s->type->file); if (files.isEmpty()) { chooseFile(); return; }
    const int at = files.indexOf (rig.resolve (s->file)); rig.setFile (s->uid, files[at < 0 ? 0 : (at + d + files.size()) % files.size()]);
}

void BlockPanel::poll()
{
    for (auto* k : knobs) k->poll(); for (auto* c : choices) c->poll(); for (auto* s : switches) s->poll(); if (curve) curve->poll();
    if (selection.kind != Selection::Kind::block) return;
    auto* s = rig.find (selection.uid); if (s == nullptr) return;
    const bool on = s->block->on; if (power && power->getToggleState() != on) { power->setToggleState (on, dontSendNotification); power->setButtonText (powerText (on)); repaint(); }
    if (status) if (const auto t = u8 (s->block->status()); t != warning) { warning = t; repaint (plate); }
    if (reduction) reduction->set (dbToGain (-60.0f + 3.0f * std::min (20.0f, s->block->aux.load())));
}

void BlockPanel::paint (Graphics& g)
{
    g.fillAll (colours::stage);
    if (selection.kind == Selection::Kind::none) { g.setColour (colours::dim); g.setFont (text (16)); g.drawFittedText (u8 ("Elige un bloque de la pedalera para ver sus controles"), getLocalBounds(), Justification::centred, 2); return; }
    auto head = getLocalBounds().reduced (18, 0).removeFromTop (60);
    g.setColour (colours::ivory); g.setFont (label (25, true)); g.drawText (title, head.removeFromTop (36).withTrimmedTop (6), Justification::centredLeft);
    g.setColour (colours::dim); g.setFont (text (14)); g.drawFittedText (subtitle, head.withTrimmedTop (-1), Justification::topLeft, 1, 0.85f);

    const auto p = plate.toFloat(); const bool on = selection.kind != Selection::Kind::block || (shownBlock != nullptr && shownBlock->on);
    auto body = on ? face : face.withMultipliedSaturation (0.5f).darker (0.35f);
    if (amp)
    {
        // Panel metálico enmarcado por el forro del amplificador.
        g.setColour (Colour (0xff14110f)); g.fillRoundedRectangle (p, 8); g.setColour (colours::ivory.withAlpha (0.45f)); g.drawRoundedRectangle (p.reduced (5), 5, 1.4f);
        const auto in = p.reduced (11); g.setGradientFill (ColourGradient (body.brighter (0.16f), in.getX(), in.getY(), body.darker (0.12f), in.getX(), in.getBottom(), false)); g.fillRoundedRectangle (in, 3);
    }
    else { g.setGradientFill (ColourGradient (body.brighter (0.10f), p.getX(), p.getY(), body.darker (0.16f), p.getX(), p.getBottom(), false)); g.fillRoundedRectangle (p, 8); g.setColour (Colours::white.withAlpha (0.14f)); g.drawLine (p.getX() + 8, p.getY() + 1, p.getRight() - 8, p.getY() + 1, 1.2f); }
    if (selection.kind == Selection::Kind::block)
    {
        const float o = 11; for (auto c : { p.getTopLeft().translated (o, o), p.getTopRight().translated (-o, o), p.getBottomLeft().translated (o, -o), p.getBottomRight().translated (-o, -o) })
        { if (amp) break; const auto screw = Rectangle<float> (7, 7).withCentre (c); g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (screw.expanded (1)); g.setColour (Colour (0xffb8bcc1)); g.fillEllipse (screw); g.setColour (Colours::black.withAlpha (0.5f)); g.drawLine (screw.getX() + 1.5f, screw.getBottom() - 1.5f, screw.getRight() - 1.5f, screw.getY() + 1.5f, 1.1f); }
    }
    if (reduction) { g.setColour (ink); g.setFont (label (13)); g.drawText (u8 ("Reducción"), reduction->getBounds().translated (-88, 0).withWidth (80).expanded (0, 6), Justification::centredRight); }
    if (fileLine.isNotEmpty() && fileNext) { g.setColour (ink.withAlpha (0.85f)); g.setFont (text (13)); const int x = fileNext->getRight() + 14; g.drawFittedText (fileLine, { x, fileNext->getY(), std::max (10, plate.getRight() - 24 - x), fileNext->getHeight() }, Justification::centredLeft, 2, 0.8f); }
    if (warning.isNotEmpty()) { const bool bad = selection.kind == Selection::Kind::block; g.setColour (status ? ink : bad ? colours::lamp : colours::dim); g.setFont (text (13.5f)); g.drawFittedText (warning, plate.withTop (plate.getBottom() - 30).reduced (24, 4), Justification::centredLeft, 1, 0.7f); }
}

void BlockPanel::layoutKnobs (Rectangle<int> r)
{
    const int n = knobs.size(); if (n == 0) return;
    // Busca el reparto en filas que da las perillas más grandes.
    int bestRows = 1; float best = 0;
    for (int rows = 1; rows <= 3; ++rows) { const int cols = (n + rows - 1) / rows; const float size = std::min ({ (float) r.getWidth() / (float) cols - 14, (float) r.getHeight() / (float) rows - 42, 104.0f }); if (size > best + 4) { best = size; bestRows = rows; } }
    const int cols = (n + bestRows - 1) / bestRows, cw = std::min (r.getWidth() / cols, (int) best + 58), ch = std::min (r.getHeight() / bestRows, (int) best + 52);
    const int top = r.getCentreY() - ch * bestRows / 2;
    for (int i = 0; i < n; ++i) { const int row = i / cols, inRow = std::min (cols, n - row * cols), x0 = r.getCentreX() - cw * inRow / 2; knobs[i]->setBounds (Rectangle<int> (x0 + (i % cols) * cw, top + row * ch, cw, ch).reduced (3, 2)); }
}

void BlockPanel::resized()
{
    auto r = getLocalBounds().reduced (18, 0); auto head = r.removeFromTop (60).withTrimmedTop (8).withHeight (32); r.removeFromBottom (16);
    if (remove) { remove->setBounds (head.removeFromRight (role == Role::normal ? 70 : 130)); head.removeFromRight (4); } if (copy) { copy->setBounds (head.removeFromRight (80)); head.removeFromRight (8); } if (power) power->setBounds (head.removeFromRight (104));
    for (auto* b : buttons) { b->setBounds (head.removeFromRight (160)); head.removeFromRight (6); }
    plate = r; auto in = plate.reduced (amp ? 28 : 24, amp ? 20 : 14); if (warning.isNotEmpty()) in.removeFromBottom (18);
    if (filePick) { auto row = in.removeFromTop (32); filePick->setBounds (row.removeFromLeft (std::min (280, row.getWidth() / 2))); row.removeFromLeft (4); filePrev->setBounds (row.removeFromLeft (32)); row.removeFromLeft (4); fileNext->setBounds (row.removeFromLeft (32)); in.removeFromTop (8); }
    if (choices.size() + switches.size() > 0)
    {
        auto row = in.removeFromTop (choices.isEmpty() ? 26 : 48);
        for (auto* c : choices) { c->setBounds (row.removeFromLeft (std::min (c->naturalWidth(), row.getWidth()))); row.removeFromLeft (26); }
        for (auto* s : switches) { s->setBounds (row.removeFromLeft (std::min (s->naturalWidth(), row.getWidth())).withTrimmedTop (choices.isEmpty() ? 0 : 20)); row.removeFromLeft (20); }
        in.removeFromTop (6);
    }
    if (reduction) { reduction->setBounds (in.removeFromBottom (12).withTrimmedLeft (110).withTrimmedRight (40)); in.removeFromBottom (6); }
    if (curve)
    {
        const bool eq = knobs.size() > 8;
        if (eq) { const int h = std::max (90, in.getHeight() - 104); curve->setBounds (in.removeFromTop (h)); in.removeFromTop (6);
                  const int w = in.getWidth() / std::max (1, knobs.size()); for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (in.getX() + i * w, in.getY(), w, in.getHeight()); return; }
        curve->setBounds (in.removeFromRight (in.getWidth() * 2 / 5).reduced (0, 4)); in.removeFromRight (16);
    }
    layoutKnobs (in);
}
} // namespace gsc
