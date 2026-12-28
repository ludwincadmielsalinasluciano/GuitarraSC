#include "Browser.h"

namespace gsc
{
using namespace juce;

// Las familias del catálogo, en el orden en que se suelen conectar.
struct Family { const char* name; std::vector<Group> groups; };
static const std::vector<Family>& families()
{
    static const std::vector<Family> list { { "Todos", { Group::gain, Group::amp, Group::cab, Group::dynamics, Group::tone, Group::modulation, Group::time, Group::pitch, Group::routing } },
        { "Ganancia", { Group::gain } }, { "Amplis", { Group::amp } }, { "Cabinas", { Group::cab } }, { "Dinámica", { Group::dynamics } }, { "EQ y wah", { Group::tone } }, { "Modulación", { Group::modulation } }, { "Tiempo", { Group::time, Group::pitch } } };
    return list;
}
// Los tipos con un solo aparato comparten rótulo; los demás tienen el suyo.
static String shelf (const BlockType& t)
{
    if (t.models.size() > 1) return u8 (t.name); if (t.file == FileKind::nam) return "Capturas";
    switch (t.group) { case Group::tone: return "Ecualizadores"; case Group::pitch: return u8 ("Afinación"); case Group::routing: return "Caminos"; default: return u8 (t.name); }
}

Browser::Browser (Rig& r) : rig (r)
{
    for (int f = 0; f < (int) families().size(); ++f) { auto* b = filters.add (new BarButton (u8 (families()[(size_t) f].name))); b->size = 12; b->quiet = true; b->onClick = [this, f] { setFilter (f); }; b->setToggleState (f == 0, dontSendNotification); addChildComponent (b); }
    int i = 0; for (auto* n : { "Presets", "NAM", "IR", "Bloques" }) { auto* b = tabs.add (new BarButton (n)); b->quiet = true; b->size = 13; b->onClick = [this, i] { setTab (i); }; addAndMakeVisible (b); ++i; }
    tabs[2]->setTooltip (u8 ("Respuestas de cabina (WAV)"));
    search.setFont (text (14)); search.setTextToShowWhenEmpty ("Buscar", colours::dim); search.setIndents (14, 7); search.onTextChange = [this] { refresh(); }; search.setTitle ("Buscar"); addAndMakeVisible (search);
    close.quiet = true; close.size = 13; close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (close); list.setModel (this); list.setTitle ("Biblioteca"); list.addMouseListener (this, true); addAndMakeVisible (list);
    for (auto* b : { &first, &second }) { b->size = 13.5f; addAndMakeVisible (b); }
    setTab (tabPresets);
}
void Browser::setFilter (int f) { filter = f; for (int i = 0; i < filters.size(); ++i) filters[i]->setToggleState (i == f, dontSendNotification); refresh(); list.getViewport()->setViewPosition (0, 0); }
void Browser::setTab (int t)
{
    for (auto* b : filters) b->setVisible (t == tabBlocks);
    tab = t; for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == t, dontSendNotification); search.setText ({}, dontSendNotification); search.setTextToShowWhenEmpty (t == tabBlocks ? u8 ("Buscar por nombre, marca o modelo") : String ("Buscar"), colours::dim); list.setRowHeight (t == tabPresets ? 46 : t == tabBlocks ? 54 : 34);
    first.setButtonText (t == tabPresets ? "Preset nuevo" : "Importar"); first.setTooltip (t == tabPresets ? u8 ("Empieza con un amplificador y una cabina") : u8 ("También puedes arrastrar archivos o carpetas a la ventana"));
    first.onClick = [this] { if (tab == tabPresets) rig.newPreset(); else import(); };
    second.setButtonText (t == tabPresets ? "Importar" : "TONE3000"); second.setTooltip (t == tabPresets ? "Archivos .gsc" : u8 ("Abre tone3000.com en el navegador para buscar capturas e IR"));
    second.onClick = [this] { if (tab == tabPresets) import(); else URL ("https://www.tone3000.com").launchInDefaultBrowser(); };
    first.setVisible (t != tabBlocks); second.setVisible (t != tabBlocks); refresh(); resized(); list.getViewport()->setViewPosition (0, 0);
}
void Browser::refresh()
{
    rows.clear(); const auto q = search.getText().trim(); const auto match = [&] (const String& s) { return q.isEmpty() || s.containsIgnoreCase (q); };
    if (tab == tabPresets)
    {
        String last; bool first_ = true; const auto& p = rig.presets(); const bool anyUser = ! p.empty() && ! p.front().isFactory();
        for (int i = 0; i < (int) p.size(); ++i)
        {
            const auto& e = p[(size_t) i]; if (! match (e.name + " " + e.group)) continue; const auto section = e.isFactory() ? u8 ("De fábrica") : u8 ("Mis presets");
            if ((first_ || section != last) && (anyUser || first_)) { Row h; h.text = section; h.header = true; rows.push_back (h); } first_ = false; last = section;
            Row r; r.text = e.name; r.detail = presetCode (i); r.index = i; r.blocks = presetLights (e); rows.push_back (r);
        }
    }
    else if (tab == tabBlocks)
    {
        // Una fila por aparato, con la marca y el modelo que lo inspiran.
        std::vector<std::pair<String, std::vector<Row>>> shelves;
        for (const auto group : families()[(size_t) filter].groups) for (auto& t : blockTypes()) if (t.group == group && t.role != Role::join)
        {
            const auto name = shelf (t); auto it = std::find_if (shelves.begin(), shelves.end(), [&] (auto& x) { return x.first == name; }); if (it == shelves.end()) { shelves.push_back ({ name, {} }); it = std::prev (shelves.end()); }
            for (int i = 0; i < std::max (1, (int) t.models.size()); ++i)
            {
                const auto* m = t.model (i); Row r; r.text = t.role == Role::split ? "Dos caminos" : deviceName (t, m); r.type = &t; r.model = i; r.drag = "tipo:" + u8 (t.id) + (t.models.size() > 1 ? "#" + String (i) : String()); r.detail = m != nullptr ? inspiration (*m) : u8 (t.description);
                if (match (r.text + " " + u8 (t.name) + " " + (m != nullptr ? inspiration (*m, true) + " " + u8 (m->note) : r.detail))) it->second.push_back (std::move (r));
            }
        }
        for (auto& [name, found] : shelves) if (! found.empty()) { Row h; h.text = name + (found.size() > 1 ? "  " + String (found.size()) : String()); h.header = true; rows.push_back (h); for (auto& r : found) rows.push_back (std::move (r)); }
    }
    else
    {
        const auto kind = tab == tabNam ? FileKind::nam : FileKind::ir; String last;
        for (auto& f : rig.files (kind))
        {
            if (! match (f.getFileNameWithoutExtension() + " " + f.getParentDirectory().getFileName())) continue; const auto dir = f.getParentDirectory() == rig.folder (kind) ? String() : f.getParentDirectory().getRelativePathFrom (rig.folder (kind));
            if (dir != last) { Row h; h.text = dir; h.header = true; rows.push_back (h); last = dir; } Row r; r.text = f.getFileNameWithoutExtension(); r.file = f; r.drag = "archivo:" + f.getFullPathName(); rows.push_back (r);
        }
    }
    list.updateContent(); list.repaint(); repaint();
}
const Image& Browser::picture (const BlockType& t, int model)
{
    auto& i = pictures[{ &t, model }]; if (i.isValid()) return i; constexpr float h = 44; const float w = DeviceArt::width (t, h); i = Image (Image::ARGB, (int) std::ceil (w + 8) * 2, (int) (h + 8) * 2, true);
    Slot s; s.type = &t; s.block = t.create (t); if (const int p = t.modelParam(); p >= 0) s.block->param[(size_t) p] = (float) model; if (hasCurve (t)) s.block->prepare (48000, 128);      // solo las curvas necesitan el sonido en marcha
    Graphics g (i); g.addTransform (AffineTransform::scale (2)); DeviceArt::draw (g, t.role == Role::normal ? Rectangle<float> (4, 4, w, h) : Rectangle<float> (4, 4 + (h - w) * 0.5f, w, w), s, false); return i;
}
void Browser::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (colours::raised.withAlpha (0.72f), 0, 0, colours::panel.withAlpha (0.78f), 0, (float) getHeight(), false)); g.fillAll(); g.setColour (stage::hairline); g.fillRect (getWidth() - 1, 0, 1, getHeight()); g.setColour (colours::dim); g.setFont (caps (12)); g.drawText ("BIBLIOTECA", 14, 0, 160, 44, Justification::centredLeft);
    inset (g, tabs[0]->getBounds().getUnion (tabs[3]->getBounds()).toFloat().expanded (3), 18, colours::line);
    if (! rows.empty()) return; g.setColour (colours::dim); g.setFont (text (14)); const auto r = list.getBounds().reduced (10).withHeight (120);
    g.drawFittedText (search.getText().isNotEmpty() ? u8 ("Nada coincide con la búsqueda") : tab == tabNam ? u8 ("Aún no tienes capturas. Descarga archivos .nam de TONE3000 y arrástralos a esta ventana.") : u8 ("Aún no tienes respuestas de cabina. Arrastra archivos WAV a esta ventana."), r, Justification::topLeft, 6);
}
void Browser::resized()
{
    auto r = getLocalBounds().withTrimmedRight (1).reduced (10, 0); r.removeFromBottom (10); auto head = r.removeFromTop (44); close.setBounds (head.removeFromRight (28).withSizeKeepingCentre (28, 28)); auto top = r.removeFromTop (34).reduced (3); const int w = top.getWidth(); const std::array<float, 4> share { 0.30f, 0.20f, 0.18f, 0.32f };
    for (int i = 0; i < 4; ++i) tabs[i]->setBounds (i == 3 ? top : top.removeFromLeft ((int) ((float) w * share[(size_t) i])));
    r.removeFromTop (8); search.setBounds (r.removeFromTop (34)); r.removeFromTop (6);
    if (tab == tabBlocks) { for (int row = 0; row < 2; ++row) { auto line = r.removeFromTop (28); const int each = line.getWidth() / 4; for (int i = 0; i < 4; ++i) filters[row * 4 + i]->setBounds (line.removeFromLeft (each).reduced (1)); } r.removeFromTop (2); }
    if (first.isVisible()) { auto b = r.removeFromBottom (34); first.setBounds (b.removeFromLeft (b.getWidth() / 2 - 3)); b.removeFromLeft (6); second.setBounds (b); r.removeFromBottom (8); } list.setBounds (r);
}
void Browser::paintListBoxItem (int i, Graphics& g, int w, int h, bool)
{
    if (! isPositiveAndBelow (i, (int) rows.size())) return; const auto& r = rows[(size_t) i];
    if (r.header) { g.setColour (colours::dim); g.setFont (caps (11.5f)); const auto t = upper (r.text); const int tw = std::min (w - 20, GlyphArrangement::getStringWidthInt (caps (11.5f), t) + 6); g.drawText (t, 6, h - 24, tw, 18, Justification::centredLeft); g.setColour (stage::hairline); g.fillRect (tw + 12, h - 15, std::max (0, w - tw - 18), 1); return; }
    bool active = tab == tabPresets && r.index == rig.currentIndex(); if (r.file != File()) for (auto& s : rig.slots()) active |= s.file.isNotEmpty() && rig.resolve (s.file) == r.file;
    auto a = Rectangle<int> (w, h).reduced (2, 1); const auto key = tab == tabPresets ? colours::good : colours::accent;      // el preset suena; el archivo está elegido
    if (active) stage::body (g, a.toFloat(), 12, stage::mix (colours::panel, key, 0.17f), false, key, 1.0f); else if (i == hovered) stage::body (g, a.toFloat(), 12, stage::control, false, colours::line, 0.7f);
    a = Rectangle<int> (w, h).reduced (14, 0).withTrimmedRight (-4); const auto name = r.text + (active && tab == tabPresets && rig.isModified() ? " *" : "");
    if (r.type != nullptr)
    {
        const auto& p = picture (*r.type, r.model); g.drawImage (p, a.removeFromLeft (48).toFloat().withSizeKeepingCentre ((float) p.getWidth() * 0.5f, (float) p.getHeight() * 0.5f)); a.removeFromLeft (10); auto t = a.withSizeKeepingCentre (a.getWidth(), 38); const auto* m = r.type->model (r.model);
        g.setColour (colours::ivory); g.setFont (text (14.5f, true)); g.drawText (name, t.removeFromTop (20), Justification::centredLeft, true); g.setFont (text (12.5f)); g.setColour (m != nullptr ? stage::mix (colours::dim, glow (*r.type, m), 0.55f) : colours::dim); g.drawFittedText (r.detail, t, Justification::centredLeft, 1, 0.8f); return;
    }
    if (tab != tabPresets) { g.setColour (active ? colours::accent : colours::ivory); g.setFont (text (14, active)); g.drawText (name, a, Justification::centredLeft, true); return; }
    g.setColour (active ? key : colours::dim); g.setFont (text (13.5f, true)); g.drawText (r.detail, a.removeFromLeft (34), Justification::centredLeft);
    if (active) { const auto tag = a.removeFromRight (72).toFloat().withSizeKeepingCentre (70, 20); stage::body (g, tag, 10, key, true, key); g.setColour (stage::inkLit (key)); g.setFont (text (12, true)); g.drawText ("Sonando", tag, Justification::centred); a.removeFromRight (6); }
    auto t = a.withSizeKeepingCentre (a.getWidth(), 34); g.setColour (active ? Colours::white : colours::ivory); g.setFont (text (14.5f, true)); g.drawText (name, t.removeFromTop (21), Justification::centredLeft, true);
    lights (g, t.toFloat().withTrimmedTop (3).withHeight (8), r.blocks, 7);
}
String Browser::getTooltipForRow (int i)
{ if (! isPositiveAndBelow (i, (int) rows.size()) || rows[(size_t) i].header) return {}; return tab == tabPresets ? u8 ("Program Change ") + String (rows[(size_t) i].index) : tab == tabBlocks ? [&] { const auto& r = rows[(size_t) i]; const auto* m = r.type->model (r.model); return (m != nullptr ? u8 (m->note) + " " : String()) + u8 ("Arrástralo a la cadena o haz clic para ponerlo al final."); }() : u8 ("Clic: usarla en el bloque elegido. También puedes arrastrarla."); }
var Browser::getDragSourceDescription (const SparseSet<int>& s) { return s.isEmpty() || rows[(size_t) s[0]].drag.isEmpty() ? var() : var (rows[(size_t) s[0]].drag); }
void Browser::activate (int i)
{
    if (! isPositiveAndBelow (i, (int) rows.size()) || rows[(size_t) i].header) return; const auto r = rows[(size_t) i];
    if (tab == tabPresets) rig.loadPreset (r.index); else if (tab == tabBlocks) { if (onType) onType (r.drag.substring (5)); } else if (onFile) onFile (tab == tabNam ? FileKind::nam : FileKind::ir, r.file);
}
void Browser::listBoxItemClicked (int i, const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) { activate (i); return; }
    if (! isPositiveAndBelow (i, (int) rows.size()) || rows[(size_t) i].header) return; const auto r = rows[(size_t) i]; PopupMenu m;
    if (tab == tabPresets)
    {
        const auto& p = rig.presets()[(size_t) r.index]; if (p.isFactory()) m.addItem (u8 ("Los presets de fábrica no se pueden borrar"), false, false, [] {});
        else { m.addItem (u8 ("Mostrar en la carpeta"), [f = p.file] { f.revealToUser(); }); m.addItem ("Enviar a la papelera", [this, k = r.index] { rig.deletePreset (k); }); }
    }
    else if (r.file != File()) { m.addItem ("Mostrar en la carpeta", [f = r.file] { f.revealToUser(); }); m.addItem ("Enviar a la papelera", [this, f = r.file] { f.moveToTrash(); refresh(); }); }
    if (m.getNumItems() > 0) m.showMenuAsync (PopupMenu::Options().withTargetComponent (*this).withMousePosition());
}
void Browser::import()
{
    const bool presets = tab == tabPresets; chooser = std::make_unique<FileChooser> ("Importar", File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), presets ? "*.gsc" : "*.nam;*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& c) { StringArray p; for (auto& f : c.getResults()) p.add (f.getFullPathName()); if (! p.isEmpty()) rig.importFiles (p); });
}
} // namespace gsc
