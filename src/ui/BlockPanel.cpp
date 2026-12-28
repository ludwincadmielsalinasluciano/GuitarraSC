#include "BlockPanel.h"
#include "dsp/Blocks.h"

namespace gsc
{
using namespace juce;

// ----------------------------------------------------------------------------------- Curva
const std::array<CurveView::Node, 6>& CurveView::nodes()
{
    static const std::array<Node, 6> n { { { "corte_bajo", nullptr, nullptr, 0xff94a3b8 }, { "f1", "g1", nullptr, 0xffff6d00 }, { "f2", "g2", "q2", 0xffaeea00 }, { "f3", "g3", "q3", 0xff2979ff }, { "f4", "g4", nullptr, 0xff7c4dff }, { "corte_alto", nullptr, nullptr, 0xff94a3b8 } } };
    return n;
}
CurveView::CurveView (Rig& r, std::uint32_t u) : rig (r), uid (u)
{
    auto* s = rig.find (uid); editable = s != nullptr && std::strcmp (s->type->id, "eq") == 0; centred = s != nullptr && hasCurve (*s->type); range = centred && s->type->file == FileKind::none ? 18.0f : 24.0f; if (s != nullptr) ink = glow (*s->block);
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
    const auto r = getLocalBounds().toFloat(); inset (g, r, 12, colours::line);
    g.setFont (text (11));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) { const float x = xOf (f); g.setColour (stage::hairline.withAlpha (0.8f)); g.fillRect (x, 1.0f, 1.0f, r.getHeight() - 2); g.setColour (colours::dim); g.drawText (f >= 1000 ? String (roundToInt (f / 1000)) + "k" : String (roundToInt (f)), Rectangle<float> (x + 3, r.getBottom() - 16, 40, 14), Justification::centredLeft); }
    for (float d = -range + 6; d < range; d += 6) { g.setColour (d == 0 ? colours::line : stage::hairline.withAlpha (0.8f)); g.fillRect (1.0f, yOf (d), r.getWidth() - 2, 1.0f); }
    if (gain.size() != hz.size()) return;
    Path p; for (size_t i = 0; i < hz.size(); ++i) { const Point<float> q (xOf (hz[i]), std::clamp (yOf (gainToDb (gain[i])), 1.0f, r.getHeight() - 1)); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
    auto fill = p; fill.lineTo (r.getRight(), centred ? yOf (0) : r.getBottom()); fill.lineTo (0, centred ? yOf (0) : r.getBottom()); fill.closeSubPath();
    { const Graphics::ScopedSaveState save (g); Path edge; edge.addRoundedRectangle (r.reduced (1), 11); g.reduceClipRegion (edge);
        ColourGradient under (ink.withAlpha (0.42f), 0, 0, ink.withAlpha (centred ? 0.42f : 0.02f), 0, r.getBottom(), false); if (centred) under.addColour (0.5, ink.withAlpha (0.05f)); g.setGradientFill (under); g.fillPath (fill); neon (g, p, ink, 2.2f, 1); }
    if (! spectra.hz.empty())
    {
        float x = 10; const auto line = [&] (const std::vector<float>& db, Colour c, const char* name)
        {
            if (db.size() == spectra.hz.size()) { Path q; for (size_t i = 0; i < db.size(); ++i) { const Point<float> at (xOf (spectra.hz[i]), std::clamp (yOf (db[i]), 1.0f, r.getHeight() - 1)); if (i == 0) q.startNewSubPath (at); else q.lineTo (at); } g.setColour (c.withAlpha (0.9f)); g.strokePath (q, PathStrokeType (1.5f)); }
            const auto label_ = u8 (name); g.setFont (text (12.5f, true)); const float w = GlyphArrangement::getStringWidth (text (12.5f, true), label_); g.setColour (c); g.fillRect (x, 12.0f, 10.0f, 2.5f); g.drawText (label_, Rectangle<float> (x + 14, 5, w + 6, 16), Justification::centredLeft); x += w + 30;
        };
        line (spectra.mine, colours::guitar, "Tu sonido"); line (spectra.reference, Colours::white, "Referencia"); line ({}, stage::onDark (ink), "Corrección");
    }
    if (editable) for (int i = 0; i < 6; ++i)
    {
        const auto& n = nodes()[(size_t) i]; const auto c = position (n); const float d = i == active ? 17.0f : 13.0f;
        g.setColour (Colour (n.colour)); if (n.gain == nullptr) { g.fillRoundedRectangle (Rectangle<float> (6, d + 5).withCentre (c), 2); continue; }
        const auto dot = Rectangle<float> (d + 7, d + 7).withCentre (c); if (i == active) stage::glow (g, dot, dot.getWidth() * 0.5f, Colour (n.colour), 0.8f, 8); stage::body (g, dot, dot.getWidth() * 0.5f, Colour (n.colour), true, Colour (n.colour)); g.setColour (stage::inkLit (Colour (n.colour))); g.setFont (text (12, true)); g.drawText (String (i), dot, Justification::centred);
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

// ----------------------------------------------------------------------------------- Aparato
Rectangle<float> DeviceView::art() const
{
    const auto* s = rig.find (uid); if (s == nullptr) return {}; const auto r = getLocalBounds().toFloat().reduced (16, 14); float h = std::min (r.getHeight(), 260.0f); const float w = DeviceArt::width (*s->type, h); if (w > r.getWidth()) h *= r.getWidth() / w;
    return Rectangle<float> (DeviceArt::width (*s->type, h), h).withCentre (r.getCentre());
}
void DeviceView::paint (Graphics& g)
{
    const auto* s = rig.find (uid); if (s == nullptr) return; const auto r = getLocalBounds().toFloat(); const auto c = glow (*s->block); const bool on = s->block->on; const auto box = art(); stage::pane (g, r, 16, on ? stage::mix (stage::hairline, c, 0.65f) : stage::hairline);
    if (on) { shine (g, r, 16, r.getCentre(), r.getWidth() * 0.95f, r.getHeight() * 0.75f, c, 0.15f); shine (g, r, 16, { r.getCentreX(), box.getBottom() + 4 }, box.getWidth() * 0.8f, 26, c, 0.42f); }
    DeviceArt::draw (g, box, *s, false);
}
void DeviceView::mouseMove (const MouseEvent& e) { const auto* s = rig.find (uid); setMouseCursor (s != nullptr && (DeviceArt::footswitch (art(), *s->type).contains (e.position) || (onPick && art().contains (e.position))) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void DeviceView::mouseDown (const MouseEvent& e) { const auto* s = rig.find (uid); if (s != nullptr && DeviceArt::footswitch (art(), *s->type).contains (e.position)) { rig.pressBlock (uid); repaint(); } else if (onPick && art().contains (e.position)) onPick(); }
void DeviceView::poll()
{
    const auto* s = rig.find (uid); if (s == nullptr) return; std::vector<float> now { s->block->on ? 1.0f : 0.0f }; for (size_t i = 0; i < s->type->params.size(); ++i) now.push_back (s->block->param[i]);
    if (now != seen) { seen = std::move (now); repaint(); }
}

// ----------------------------------------------------------------------------------- Panel
// En qué tarjeta va cada control. Primero se busca «bloque.control» y luego solo el control.
static const char* sectionOf (const BlockType& t, const ParamInfo& p)
{
    static const std::map<std::string, const char*> table {
        { "eqpultec.ancho", "Agudos" }, { "grave_sube", "Graves" }, { "grave_baja", "Graves" }, { "agudo_sube", "Agudos" }, { "eqpultec.corte", "Agudos" }, { "valvulas", "Color" }, { "hierro", "Color" }, { "eqconsola.graves", "Bandas" }, { "eqconsola.medios", "Bandas" }, { "eqconsola.agudos", "Bandas" }, { "eqapi.graves", "Bandas" }, { "eqapi.medios", "Bandas" }, { "eqapi.agudos", "Bandas" },
        { "octava1", "Voces" }, { "octava2", "Voces" }, { "directo", "Voces" }, { "reduccion", "Dinámica" }, { "espera", "Dinámica" }, { "sala", "Micrófono" }, { "vibrato.entrada", "Movimiento" }, { "eq.corte_bajo", "Cortes" }, { "eq.corte_alto", "Cortes" }, { "f1", "Graves" }, { "g1", "Graves" }, { "f2", "Medios 1" }, { "g2", "Medios 1" }, { "q2", "Medios 1" }, { "f3", "Medios 2" }, { "g3", "Medios 2" }, { "q3", "Medios 2" }, { "f4", "Agudos" }, { "g4", "Agudos" },
        { "nivel_a", "Camino A" }, { "pan_a", "Camino A" }, { "nivel_b", "Camino B" }, { "pan_b", "Camino B" }, { "retardo_b", "Camino B" }, { "corte", "Cruce" },
        { "nivel", "Salida" }, { "salida", "Salida" }, { "mezcla", "Salida" }, { "master", "Salida" },
        { "ganancia", "Ganancia" }, { "drive", "Ganancia" }, { "fuzz", "Ganancia" }, { "entrada", "Ganancia" }, { "sag", "Ganancia" },
        { "graves", "Tono" }, { "medios", "Tono" }, { "agudos", "Tono" }, { "presencia", "Tono" }, { "tono", "Tono" }, { "cuerpo", "Tono" }, { "corte_bajo", "Tono" }, { "corte_alto", "Tono" }, { "brillo", "Tono" }, { "amp.profundidad", "Tono" },
        { "umbral", "Dinámica" }, { "relacion", "Dinámica" }, { "ataque", "Dinámica" }, { "liberacion", "Dinámica" }, { "compresion", "Altavoz" }, { "saturacion", "Altavoz" }, { "micro", "Micrófono" }, { "distancia", "Micrófono" },
        { "volumen.posicion", "Pedal" }, { "minimo", "Pedal" }, { "gradual", "Pedal" }, { "posicion", "Filtro" }, { "sensibilidad", "Filtro" }, { "resonancia", "Filtro" },
        { "velocidad", "Movimiento" }, { "profundidad", "Movimiento" }, { "ancho", "Movimiento" }, { "manual", "Movimiento" }, { "realimentacion", "Movimiento" }, { "estereo", "Movimiento" }, { "inercia", "Movimiento" }, { "equilibrio", "Altavoz" }, { "modulacion", "Movimiento" }, { "movimiento", "Movimiento" },
        { "tiempo", "Tiempo" }, { "repeticiones", "Tiempo" }, { "decaimiento", "Tiempo" }, { "predelay", "Tiempo" }, { "sostener.entrada", "Tiempo" }, { "caida", "Tiempo" }, { "semitonos", "Afinación" }, { "cents", "Afinación" }, { "cantidad", "Corrección" }, { "limite", "Corrección" } };
    if (isGraphicEq (t) && p.id[0] == 'b') return "Bandas";
    if (const auto it = table.find (std::string (t.id) + "." + p.id); it != table.end()) return it->second; const auto it = table.find (p.id); return it != table.end() ? it->second : "Controles";
}
// Dentro de una tarjeta que ya se llama «Medios 1» basta con «Frecuencia».
static const char* shortName (const BlockType& t, const ParamInfo& p)
{
    const std::string id = p.id; if (std::strcmp (t.id, "eq") == 0 && id.size() == 2) return id[0] == 'f' ? "Frec." : id[0] == 'g' ? "Ganancia" : "Ancho";
    if (t.role == Role::join) { if (id.starts_with ("nivel_")) return "Nivel"; if (id.starts_with ("pan_")) return "Panorama"; if (id == "retardo_b") return "Retardo"; } return p.name;
}

BlockPanel::BlockPanel (Rig& r, bool alone) : rig (r), standalone (alone)
{
    back.onClick = [this] { if (onStep) onStep (-1); }; forward.onClick = [this] { if (onStep) onStep (1); }; done.onClick = [this] { if (onClose) onClose(); }; done.outlined = true; done.setTooltip ("Volver a la pedalera. Tecla Esc"); for (auto* b : { &back, &forward, &done }) addAndMakeVisible (b);
}
void BlockPanel::clear() { sections.clear(); knobs.clear(); fields.clear(); buttons.clear(); curve.reset(); device.reset(); power.reset(); remove.reset(); copy.reset(); filePick.reset(); filePrev.reset(); fileNext.reset(); reduction.reset(); shownBlock.reset(); role = Role::normal; status = false; fileLine = warning = kind = origin = {}; tint = colours::accent; shownModel = nullptr; graphic = false; }

Binding BlockPanel::bindParam (std::uint32_t uid, int i)
{
    return { [this, uid, i] { auto* s = rig.find (uid); return s != nullptr ? s->block->param[(size_t) i].load() : 0.0f; }, [this, uid, i] (float v) { rig.setParam (uid, i, v); },
             [this, uid, i] (Component& c) { PopupMenu m; if (auto* s = rig.find (uid)) m.addItem ("Volver a " + formatValue (s->type->params[(size_t) i], s->type->params[(size_t) i].def), [this, uid, i, d = s->type->params[(size_t) i].def] { rig.setParam (uid, i, d); }); addMidiItems (m, rig, uid, i); m.showMenuAsync (PopupMenu::Options().withTargetComponent (c)); },
             [this, uid, i] { const auto* m = rig.mapping (uid, i); return m != nullptr ? m->cc : -1; }, {} };
}
Binding BlockPanel::bindAtomic (std::atomic<float>& a) { return { [&a] { return a.load(); }, [&a] (float v) { a = v; }, {}, {}, {} }; }
BlockPanel::Section& BlockPanel::section (const String& t) { for (auto& s : sections) if (s.title == t) return s; Section s; s.title = t; s.tint = tint; sections.push_back (std::move (s)); return sections.back(); }
void BlockPanel::addKnob (const String& where, const ParamInfo& p, Binding b) { auto& s = section (where); s.knobs.push_back (knobs.add (new ParamKnob (p, std::move (b), s.tint, graphic))); addAndMakeVisible (knobs.getLast()); }
void BlockPanel::addField (const String& where, std::unique_ptr<Field> f) { auto& s = section (where); s.fields.push_back (fields.add (std::move (f))); addAndMakeVisible (fields.getLast()); }

void BlockPanel::show (Selection s)
{
    selection = s; clear(); total = (int) rig.slots().size(); place = 0;
    if (s.kind == Selection::Kind::input) buildInput();
    else if (s.kind == Selection::Kind::output) buildOutput();
    else if (auto* slot = s.kind == Selection::Kind::block ? rig.find (s.uid) : nullptr) buildBlock (*slot);
    else { selection = {}; title = {}; subtitle = {}; }
    resized(); repaint();
}

void BlockPanel::buildBlock (Slot& slot)
{
    const auto& t = *slot.type; const auto uid = slot.uid; shownBlock = slot.block; shownModel = slot.block->model(); graphic = isGraphicEq (t); const bool many = t.models.size() > 1, own = t.group == Group::cab && slot.block->file.loaded;
    title = many ? deviceName (*slot.block) : u8 (t.name); kind = many ? u8 (t.name) : String(); subtitle = shownModel != nullptr && ! own && t.role == Role::normal && t.file != FileKind::nam && t.file != FileKind::reference ? u8 (shownModel->note) : u8 (t.description); tint = glow (*slot.block);
    origin = shownModel == nullptr ? String() : own ? u8 ("Tu propia respuesta de cabina") : t.file == FileKind::nam ? u8 ("Neural Amp Modeler, de Steven Atkinson") : u8 ("Inspirado en ") + inspiration (*shownModel, true); for (int i = 0; i < total; ++i) if (rig.slots()[(size_t) i].uid == uid) place = i + 1;
    role = t.role; status = slot.block->status().empty() == false; const bool eq = std::strcmp (t.id, "eq") == 0;
    if (role != Role::split)
    {
        power = std::make_unique<BarButton> (powerText (slot.block->on), role == Role::join ? u8 ("Con los dos caminos o solo con el A") : u8 ("Enciende o apaga el bloque. Espacio en la cadena"), Icon::power); power->lit = colours::accent; power->setToggleState (slot.block->on, dontSendNotification);
        power->onClick = [this, uid] { if (auto* x = rig.find (uid)) rig.setOn (uid, ! x->block->on); poll(); }; addAndMakeVisible (*power);
    }
    if (role == Role::normal) { copy = std::make_unique<BarButton> ("", "Duplicar", Icon::copy); copy->onClick = [this, uid] { rig.duplicateBlock (uid); }; addAndMakeVisible (*copy); device = std::make_unique<DeviceView> (rig, uid); if (many && ! own) device->onPick = [this] { chooseModel (*device); }; addAndMakeVisible (*device); }
    remove = std::make_unique<BarButton> ("", role == Role::normal ? "Quitar de la cadena" : "Quitar los dos caminos", Icon::remove); remove->onClick = [this, uid] { const auto id = uid; MessageManager::callAsync ([safe = SafePointer<BlockPanel> (this), id] { if (safe) safe->rig.removeBlock (id); }); }; addAndMakeVisible (*remove);

    String options = hasCurve (t) ? "Frecuencias" : many && t.params[(size_t) t.modelParam()].name == std::string ("Modelo") ? "Modelo" : "Modo";
    if (t.file != FileKind::none)
    {
        const auto& f = slot.block->file; options = t.file == FileKind::nam ? "Captura" : t.file == FileKind::ir ? "Cabina" : "Referencia"; section (options).file = true;
        fileLine = f.loaded ? u8 (f.detail) + (t.file == FileKind::nam ? u8 (" · ") + String (f.modelRate / 1000.0, 1) + " kHz" + (f.calibrated ? u8 (" · con calibración") : String()) : String()) : t.file == FileKind::nam ? u8 ("Arrastra un .nam aquí o elígelo. Sin captura, la señal pasa intacta.") : t.file == FileKind::reference ? u8 ("Arrastra aquí la grabación que quieres imitar.") : u8 ("Cabina incluida. Arrastra un WAV para usar el tuyo.");
        if (slot.problem.isNotEmpty()) { warning = slot.problem; status = false; }
        else if (f.includesCab) for (auto& other : rig.slots()) if (other.type->group == Group::cab && other.block->on) { warning = u8 ("Esta captura ya incluye cabina. Apaga el bloque Cabina para no filtrar dos veces."); break; }
        filePick = std::make_unique<BarButton> (f.loaded ? u8 (f.title) : t.file == FileKind::nam ? u8 ("Elegir captura") : t.file == FileKind::reference ? u8 ("Elegir grabación") : u8 ("Elegir IR")); filePick->lit = tint; filePick->outlined = true; filePick->size = 13.5f; filePick->onClick = [this] { chooseFile(); }; addAndMakeVisible (*filePick);
        filePrev = std::make_unique<BarButton> ("", "Archivo anterior de la biblioteca", Icon::left); fileNext = std::make_unique<BarButton> ("", "Archivo siguiente de la biblioteca", Icon::right); filePrev->size = fileNext->size = 13;
        filePrev->onClick = [this] { stepFile (-1); }; fileNext->onClick = [this] { stepFile (1); }; addAndMakeVisible (*filePrev); addAndMakeVisible (*fileNext);
    }
    if (status) warning = u8 (slot.block->status());
    if (hasCurve (t) || t.group == Group::cab) { curve = std::make_unique<CurveView> (rig, uid); addAndMakeVisible (*curve); }
    if (std::strcmp (t.id, "compresor") == 0) { reduction = std::make_unique<Meter>(); reduction->horizontal = true; addAndMakeVisible (*reduction); }
    if (eq) for (const auto& [name, c] : { std::pair { "Cortes", 0xff94a3b8u }, { "Graves", 0xffff6d00u }, { "Medios 1", 0xffaeea00u }, { "Medios 2", 0xff2979ffu }, { "Agudos", 0xff7c4dffu } }) section (name).tint = Colour (c);      // como los puntos de la curva

    for (int i = 0; i < (int) t.params.size(); ++i)
    {
        const auto& p = t.params[(size_t) i];
        if (own && (p.unit == Unit::choice || std::strcmp (p.id, "sala") == 0)) continue;      // una respuesta propia ya trae su micrófono y su sala
        if (p.unit == Unit::choice) { auto field = std::make_unique<Stepper> (p, bindParam (uid, i)); if (many && i == t.modelParam()) field->onList = [this] (Component& near) { chooseModel (near); }; addField (options, std::move (field)); continue; }
        if (p.unit == Unit::toggle) { addField (options, std::make_unique<Switch> (u8 (p.name), bindParam (uid, i), colours::accent)); continue; }
        auto b = bindParam (uid, i); const bool time = std::strcmp (p.id, "tiempo") == 0;
        if (const int figure = t.indexOf ("figura"); figure >= 0 && (time || std::strcmp (p.id, "velocidad") == 0))         // con figura manda el tempo
            b.ruled = [this, uid, i, figure, time] { auto* s = rig.find (uid); const int f = s != nullptr ? roundToInt (s->block->param[(size_t) figure].load()) : 0; if (f == 0) return String(); const float ms = delayFigureMs (f, (float) rig.bpm()); return formatValue (s->type->params[(size_t) i], time ? ms : 1000.0f / ms); };
        auto shown = p; shown.name = shortName (t, p); addKnob (u8 (sectionOf (t, p)), shown, std::move (b));
    }
    std::stable_partition (sections.begin(), sections.end(), [] (const Section& s) { return s.title != "Salida"; });       // la salida, siempre al final
}

void BlockPanel::buildInput()
{
    auto& e = rig.engine; title = "Entrada"; const auto flag = [] (std::atomic<bool>& a) { return Binding { [&a] { return a ? 1.0f : 0.0f; }, [&a] (float v) { a = v > 0.5f; }, {}, {}, {} }; };
    subtitle = u8 ("Vale para todos los presets. Toca fuerte y busca que el medidor quede en verde o amarillo, sin llegar al rojo.");
    ParamInfo channel { "canal", "Canal", 0, 2, 0, Unit::choice, 0, { "Entrada 1", "Entrada 2", "Estéreo" } };
    addField ("Guitarra", std::make_unique<Stepper> (channel, Binding { [&e] { return (float) e.inputChannel.load(); }, [&e] (float v) { e.inputChannel = (int) v; }, {}, {}, {} }));
    if (standalone) addField ("Guitarra", std::make_unique<Switch> (u8 ("Entrada activada"), flag (e.inputEnabled), tint));
    addField ("Guitarra", std::make_unique<Switch> (u8 ("Puerta de ruido"), flag (e.gateOn), tint));
    addKnob ("Nivel", { "g", "Ganancia", -24, 24, 0, Unit::dB }, bindAtomic (e.inputGainDb)); addKnob ("Nivel", { "n", "Nivel interfaz", 0, 24, 12, Unit::dBu }, bindAtomic (e.interfaceDbu));
    addKnob ("Puerta", { "u", "Umbral", -90, -20, -62, Unit::dB }, bindAtomic (e.gateThresholdDb)); addKnob ("Puerta", { "r", "Cierre", 10, 600, 90, Unit::ms, 120 }, bindAtomic (e.gateReleaseMs));
    warning = u8 ("Nivel interfaz: el máximo de entrada en dBu que indica el manual de tu interfaz. Si no lo sabes, deja 12.");
    if (standalone) { auto* b = buttons.add (new BarButton ("Configurar audio", {}, Icon::audio)); b->onClick = [this] { if (onOpenAudio) onOpenAudio(); }; addAndMakeVisible (b); }
}

void BlockPanel::buildOutput()
{
    auto& e = rig.engine; title = "Salida"; const auto flag = [] (std::atomic<bool>& a) { return Binding { [&a] { return a ? 1.0f : 0.0f; }, [&a] (float v) { a = v > 0.5f; }, {}, {}, {} }; };
    subtitle = u8 ("El volumen general vale para todos los presets. El del preset se guarda con él.");
    addField (u8 ("Protección"), std::make_unique<Switch> (u8 ("Contra picos"), flag (e.limiterOn), tint)); addField (u8 ("Protección"), std::make_unique<Switch> ("Silenciar", flag (e.outputMute), colours::muted));
    addKnob ("General", { "s", "Volumen general", -40, 12, 0, Unit::dB }, bindAtomic (e.outputGainDb));
    addKnob ("Preset", { "p", "Volumen del preset", -24, 12, 0, Unit::dB }, { [this] { return rig.presetLevelDb(); }, [this] (float v) { rig.setPresetLevelDb (v); }, {}, {}, {} });
    if (standalone) { auto* b = buttons.add (new BarButton ("Abrir grabaciones")); b->onClick = [this] { rig.libraryFolder().getChildFile ("Grabaciones").startAsProcess(); }; addAndMakeVisible (b); }
}

// Todos los aparatos de ese tipo, cada uno con la marca y el modelo de donde sale.
void BlockPanel::chooseModel (Component& near)
{
    auto* s = rig.find (selection.uid); if (s == nullptr) return; const auto& t = *s->type; const int param = t.modelParam(), now = roundToInt (s->block->param[(size_t) param].load()); PopupMenu m;
    for (int i = 0; i < (int) t.models.size(); ++i)
    {
        const auto& model = t.models[(size_t) i]; PopupMenu::Item item (u8 (model.name)); auto swatch = std::make_unique<DrawableRectangle>(); swatch->setRectangle (Rectangle<float> (0, 0, 14, 14)); swatch->setCornerSize ({ 3, 3 }); swatch->setFill (glow (t, &model)); item.image = std::move (swatch);
        item.shortcutKeyDescription = inspiration (model); item.isTicked = i == now; item.action = [this, uid = s->uid, param, i] { rig.setParam (uid, param, (float) i); }; m.addItem (std::move (item));
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (near));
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
    for (auto* k : knobs) k->poll(); for (auto* f : fields) f->poll(); if (curve) curve->poll(); if (device) device->poll();
    if (selection.kind != Selection::Kind::block) return;
    auto* s = rig.find (selection.uid); if (s == nullptr) return;
    if (s->block == shownBlock && s->block->model() != shownModel) { show (selection); return; }      // otro modelo: cambian nombre, marca y color
    const bool on = s->block->on; if (power && power->getToggleState() != on) { power->setToggleState (on, dontSendNotification); power->setButtonText (powerText (on)); repaint(); }
    if (status) if (const auto t = u8 (s->block->status()); t != warning) { warning = t; repaint (strip); }
    if (reduction) reduction->set (dbToGain (-60.0f + 3.0f * std::min (20.0f, s->block->aux.load())));
}

void BlockPanel::paint (Graphics& g)
{
    sheet (g, getLocalBounds().toFloat());
    if (selection.kind == Selection::Kind::none) return;
    auto n = nameBox; stage::body (g, n.toFloat(), 14, stage::mix (colours::panel, tint, 0.20f), false, tint, 1.0f); n = n.reduced (14, 0); g.setColour (Colours::white); g.setFont (text (17, true)); g.drawFittedText (title, n.withBottom (n.getCentreY() + 5), Justification::centredLeft, 1, 0.8f);
    g.setColour (colours::dim); g.setFont (text (11.5f)); g.drawFittedText (place > 0 ? (kind.isNotEmpty() ? kind + u8 (" · ") : "Bloque ") + String (place) + " de " + String (total) : String ("Para todos los presets"), n.withTop (n.getCentreY() + 3), Justification::centredLeft, 1, 0.8f);
    if (helpBox.getWidth() > 120)
    {
        auto help = helpBox; if (origin.isNotEmpty()) { g.setColour (stage::mix (tint, Colours::white, 0.45f)); g.setFont (text (15, true)); g.drawFittedText (origin, help.removeFromTop (help.getHeight() / 2), Justification::centredLeft, 1, 0.75f); }
        g.setColour (colours::dim); g.setFont (text (13.5f)); g.drawFittedText (subtitle, help, Justification::centredLeft, origin.isNotEmpty() ? 1 : 2, 0.8f);
    }
    for (auto& s : sections) if (! s.box.isEmpty())
    {
        const auto r = s.box.toFloat(); stage::pane (g, r, 16); g.setColour (stage::onDark (s.tint)); g.setFont (caps (11.5f)); g.drawFittedText (upper (s.title), s.box.withHeight (28).reduced (6, 0).withTrimmedTop (3), Justification::centred, 1, 0.7f);
    }
    if (! fileBox.isEmpty()) { g.setColour (colours::dim); g.setFont (text (12)); g.drawFittedText (fileLine, fileBox, Justification::centredLeft, 2, 0.8f); }
    auto line = strip; if (reduction) { g.setColour (colours::dim); g.setFont (caps (11)); g.drawText (u8 ("REDUCCIÓN"), line.removeFromLeft (92), Justification::centredLeft); }
    else if (warning.isNotEmpty()) { const bool bad = selection.kind == Selection::Kind::block && ! status; g.setColour (status ? colours::ivory : bad ? stage::onDark (colours::danger) : colours::dim); g.setFont (text (13)); g.drawFittedText (warning, line, Justification::centredLeft, 1, 0.7f); }
}

void BlockPanel::layoutFields (Section& s, Rectangle<int> r)
{
    s.box = r; r = r.reduced (12, 0).withTrimmedTop (32).withTrimmedBottom (8); fileBox = s.file ? Rectangle<int>() : fileBox;
    if (s.file)
    {
        auto row = r.removeFromTop (32); fileNext->setBounds (row.removeFromRight (27)); row.removeFromRight (3); filePrev->setBounds (row.removeFromRight (27)); row.removeFromRight (5); filePick->setBounds (row); r.removeFromTop (4); fileBox = r.removeFromTop (34); r.removeFromTop (6);
    }
    const int n = (int) s.fields.size(); if (n == 0) return; const int each = Field::height + 8, perColumn = std::clamp ((r.getHeight() + 8) / each, 1, n), columns = (n + perColumn - 1) / perColumn, w = (r.getWidth() - 10 * (columns - 1)) / columns, spare = s.file ? 0 : std::max (0, r.getHeight() + 8 - perColumn * each) / 2;
    for (int i = 0; i < n; ++i) s.fields[(size_t) i]->setBounds (r.getX() + (i / perColumn) * (w + 10), r.getY() + spare + (i % perColumn) * each, w, Field::height);
}

void BlockPanel::layoutKnobs (Rectangle<int> r, int maxRows)
{
    std::vector<Section*> list; for (auto& s : sections) if (! s.knobs.empty()) list.push_back (&s); if (list.empty()) return;
    if (graphic)      // deslizadores: una sola fila a todo lo alto
    {
        int n = 0; for (auto* s : list) n += (int) s->knobs.size(); const int cell = std::min (150, (r.getWidth() - 8 * ((int) list.size() - 1) - 14 * (int) list.size()) / n); int x = r.getX();
        for (auto* s : list) { const int w = (int) s->knobs.size() * cell + 14; s->box = { x, r.getY(), w, r.getHeight() }; x += w + 8; auto in = s->box.reduced (7, 0).withTrimmedTop (28).withTrimmedBottom (6); for (auto* b : s->knobs) b->setBounds (in.removeFromLeft (cell)); }
        return;
    }
    // Busca el reparto en filas que da las perillas más grandes; a igualdad, menos filas.
    const int k = (int) list.size(), pads = 8 * (k - 1) + 14 * k; int rows = 1, cellW = 0; float best = 0;
    for (int n = 1; n <= maxRows; ++n)
    {
        int columns = 0; for (auto* s : list) columns += ((int) s->knobs.size() + n - 1) / n; const int w = (r.getWidth() - pads) / columns; const float d = std::min ({ (float) w - 12, (float) (r.getHeight() - 34) / (float) n - ParamKnob::extra, 120.0f });
        if (d > best + 6) { best = d; rows = n; cellW = w; }
    }
    int x = r.getX();
    for (auto* s : list)
    {
        const int n = (int) s->knobs.size(), columns = (n + rows - 1) / rows, used = (n + columns - 1) / columns, w = columns * cellW + 14; s->box = { x, r.getY(), w, r.getHeight() }; x += w + 8;
        const auto in = s->box.reduced (7, 0).withTrimmedTop (28).withTrimmedBottom (6); const int h = in.getHeight() / used;
        for (int i = 0; i < n; ++i) { const int row = i / columns, inRow = std::min (columns, n - row * columns); auto* b = s->knobs[(size_t) i]; b->dialSize = (int) (used < rows ? std::min ({ best * 1.25f, 120.0f, (float) cellW - 8 }) : best); b->setBounds (in.getX() + (columns - inRow) * cellW / 2 + (i % columns) * cellW, in.getY() + row * h, cellW, h); b->resized(); }
    }
}

void BlockPanel::resized()
{
    for (auto& s : sections) s.box = {}; fileBox = strip = deviceBox = {}; auto r = getLocalBounds().reduced (14, 0); auto head = r.removeFromTop (56).withSizeKeepingCentre (r.getWidth(), 40); r.removeFromBottom (12);
    if (selection.kind == Selection::Kind::none) return;
    back.setBounds (head.removeFromLeft (28)); head.removeFromLeft (4); nameBox = head.removeFromLeft (std::clamp (GlyphArrangement::getStringWidthInt (text (17, true), title) + 30, 170, 240)); head.removeFromLeft (4); forward.setBounds (head.removeFromLeft (28)); head.removeFromLeft (14); head = head.withSizeKeepingCentre (head.getWidth(), 34);
    done.setBounds (head.removeFromRight (74)); head.removeFromRight (7); if (remove) { remove->setBounds (head.removeFromRight (36)); head.removeFromRight (7); } if (copy) { copy->setBounds (head.removeFromRight (36)); head.removeFromRight (7); } if (power) { power->setBounds (head.removeFromRight (116)); head.removeFromRight (7); }
    for (auto* b : buttons) { b->setBounds (head.removeFromRight (168)); head.removeFromRight (7); } helpBox = head.withTrimmedRight (10);

    if (reduction || warning.isNotEmpty()) { strip = r.removeFromBottom (24).withTrimmedTop (6); if (reduction) reduction->setBounds (strip.withTrimmedLeft (96).withWidth (std::min (320, strip.getWidth() - 96)).withSizeKeepingCentre (std::min (320, strip.getWidth() - 96), 7)); }
    const bool eq = knobs.size() > 11;
    if (device)
    {
        // El aparato ocupa lo que pide su dibujo, sin quitarle sitio a los controles.
        const auto* s = rig.find (selection.uid); const int most = r.getWidth() * (eq ? 11 : knobs.size() > 6 ? 21 : 26) / 100, wanted = s != nullptr ? (int) DeviceArt::width (*s->type, (float) std::min (260, r.getHeight() - 28)) + 34 : 0;
        if (eq && r.getWidth() < 1100) device->setBounds (0, 0, 0, 0); else { deviceBox = r.removeFromLeft (std::min (most, wanted)); device->setBounds (deviceBox); r.removeFromLeft (8); }
    }
    for (auto& s : sections) if (s.file || ! s.fields.empty())
    {
        const int room = r.getHeight() - 40 - (s.file ? 76 : 0) + 8, perColumn = std::max (1, room / (Field::height + 8)), columns = std::max (1, ((int) s.fields.size() + perColumn - 1) / perColumn); const int w = std::min (r.getWidth() / 2, std::max (s.file ? 236 : 0, columns * (role == Role::split ? 250 : 156) + 24));
        layoutFields (s, r.removeFromLeft (w)); r.removeFromLeft (8);
    }
    if (graphic)      // los deslizadores a la izquierda y la curva que dibujan, en lo que sobre
    {
        const int n = knobs.size(), wanted = n * 78 + 36, spare = r.getWidth() - wanted - 8; const bool room = curve != nullptr && spare > 260; if (curve) curve->setBounds (room ? r.removeFromRight (std::min (spare, 620)) : Rectangle<int>()); if (room) r.removeFromRight (8);
    }
    else if (curve) { const int knobsH = eq ? 128 : 134; curve->setBounds (r.removeFromTop (std::max (60, r.getHeight() - knobsH - 8))); r.removeFromTop (8); }
    layoutKnobs (r, curve && ! graphic ? 1 : 3);
}
} // namespace gsc
