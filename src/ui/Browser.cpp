#include "Browser.h"

namespace gsc
{
using namespace juce;

Browser::Browser (Rig& r) : rig (r)
{
    int i = 0; for (auto* n : { "Presets", "NAM", "IR", "Bloques" }) { auto* b = tabs.add (new BarButton (n)); b->quiet = true; b->size = 13; b->onClick = [this, i] { setTab (i); }; addAndMakeVisible (b); ++i; }
    tabs[2]->setTooltip (u8 ("Respuestas de cabina (WAV)"));
    search.setFont (text (14)); search.setTextToShowWhenEmpty ("Buscar", colours::faint); search.setIndents (10, 7); search.onTextChange = [this] { refresh(); }; search.setTitle ("Buscar"); addAndMakeVisible (search);
    close.quiet = true; close.size = 13; close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (close); list.setModel (this); list.setTitle ("Biblioteca"); addAndMakeVisible (list);
    for (auto* b : { &first, &second }) { b->size = 13.5f; addAndMakeVisible (b); }
    setTab (tabPresets);
}
void Browser::setTab (int t)
{
    tab = t; for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == t, dontSendNotification); search.setText ({}, dontSendNotification); list.setRowHeight (t == tabPresets ? 46 : t == tabBlocks ? 54 : 34);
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
            Row r; r.text = e.name; r.detail = presetCode (i); r.index = i; r.blocks = blocksOf (e); rows.push_back (r);
        }
    }
    else if (tab == tabBlocks) { for (auto& t : blockTypes()) if (t.role != Role::join && match (t.role == Role::split ? "Dos caminos" : u8 (t.name))) { Row r; r.text = t.role == Role::split ? "Dos caminos" : u8 (t.name); r.type = &t; r.drag = "tipo:" + u8 (t.id); r.detail = u8 (t.description); rows.push_back (r); } }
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
// Los colores de los bloques de un preset, para reconocerlo sin abrirlo.
const std::vector<Colour>& Browser::blocksOf (const PresetEntry& e)
{
    const auto key = e.isFactory() ? "*" + e.name : e.file.getFullPathName() + String (e.file.getLastModificationTime().toMilliseconds()); if (const auto it = known.find (key); it != known.end()) return it->second;
    auto& out = known[key]; const auto json = JSON::parse (e.isFactory() ? e.factoryJson : e.file.getSize() < 4000000 ? e.file.loadFileAsString() : String());
    if (const auto* blocks = json["bloques"].getArray()) for (auto& b : *blocks) if (const auto* t = findBlockType (b["tipo"].toString().toStdString()); t != nullptr && t->role == Role::normal && out.size() < kMaxBlocks) out.push_back (glow (*t));
    return out;
}
const Image& Browser::picture (const BlockType& t)
{
    auto& i = pictures[&t]; if (i.isValid()) return i; constexpr float h = 42; const float w = DeviceArt::width (t, h); i = Image (Image::ARGB, (int) std::ceil (w + 6) * 2, (int) (h + 6) * 2, true);
    Slot s; s.type = &t; s.block = t.create (t); s.block->prepare (48000, 128); Graphics g (i); g.addTransform (AffineTransform::scale (2)); DeviceArt::draw (g, t.role == Role::normal ? Rectangle<float> (3, 3, w, h) : Rectangle<float> (3, 3 + (h - w) * 0.5f, w, w), s, false); return i;
}
void Browser::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0b0b10)); g.setColour (colours::line); g.fillRect (getWidth() - 1, 0, 1, getHeight()); g.setColour (colours::dim); g.setFont (caps (12)); g.drawText ("BIBLIOTECA", 14, 0, 160, 44, Justification::centredLeft);
    card (g, tabs[0]->getBounds().getUnion (tabs[3]->getBounds()).toFloat().expanded (3), colours::deck, colours::line, 9);
    if (! rows.empty()) return; g.setColour (colours::dim); g.setFont (text (14)); const auto r = list.getBounds().reduced (10).withHeight (120);
    g.drawFittedText (search.getText().isNotEmpty() ? u8 ("Nada coincide con la búsqueda") : tab == tabNam ? u8 ("Aún no tienes capturas. Descarga archivos .nam de TONE3000 y arrástralos a esta ventana.") : u8 ("Aún no tienes respuestas de cabina. Arrastra archivos WAV a esta ventana."), r, Justification::topLeft, 6);
}
void Browser::resized()
{
    auto r = getLocalBounds().withTrimmedRight (1).reduced (10, 0); r.removeFromBottom (10); auto head = r.removeFromTop (44); close.setBounds (head.removeFromRight (28).withSizeKeepingCentre (28, 28)); auto top = r.removeFromTop (34).reduced (3); const int w = top.getWidth(); const std::array<float, 4> share { 0.30f, 0.20f, 0.18f, 0.32f };
    for (int i = 0; i < 4; ++i) tabs[i]->setBounds (i == 3 ? top : top.removeFromLeft ((int) ((float) w * share[(size_t) i])));
    r.removeFromTop (8); search.setBounds (r.removeFromTop (34)); r.removeFromTop (6);
    if (first.isVisible()) { auto b = r.removeFromBottom (34); first.setBounds (b.removeFromLeft (b.getWidth() / 2 - 3)); b.removeFromLeft (6); second.setBounds (b); r.removeFromBottom (8); } list.setBounds (r);
}
void Browser::paintListBoxItem (int i, Graphics& g, int w, int h, bool)
{
    if (! isPositiveAndBelow (i, (int) rows.size())) return; const auto& r = rows[(size_t) i];
    if (r.header) { g.setColour (colours::faint.brighter (0.2f)); g.setFont (caps (11.5f)); const auto t = upper (r.text); const int tw = std::min (w - 20, GlyphArrangement::getStringWidthInt (caps (11.5f), t) + 6); g.drawText (t, 6, h - 24, tw, 18, Justification::centredLeft); g.setColour (colours::line); g.fillRect (tw + 12, h - 15, std::max (0, w - tw - 18), 1); return; }
    bool active = tab == tabPresets && r.index == rig.currentIndex(); if (r.file != File()) for (auto& s : rig.slots()) active |= s.file.isNotEmpty() && rig.resolve (s.file) == r.file;
    auto a = Rectangle<int> (w, h).reduced (2, 1); if (active) { g.setColour (colours::chosen.withAlpha (0.7f)); g.fillRoundedRectangle (a.toFloat(), 7); g.setColour (colours::accent); g.fillRoundedRectangle (a.withWidth (3).reduced (0, 5).toFloat(), 1.5f); }
    a = Rectangle<int> (w, h).reduced (10, 0); const auto name = r.text + (active && tab == tabPresets && rig.isModified() ? " *" : "");
    if (r.type != nullptr)
    {
        const auto& p = picture (*r.type); g.drawImage (p, a.removeFromLeft (46).toFloat().withSizeKeepingCentre ((float) p.getWidth() * 0.5f, (float) p.getHeight() * 0.5f)); a.removeFromLeft (10); auto t = a.withSizeKeepingCentre (a.getWidth(), 38);
        g.setColour (colours::ivory); g.setFont (text (14.5f, true)); g.drawText (name, t.removeFromTop (20), Justification::centredLeft, true); g.setColour (colours::faint.brighter (0.2f)); g.setFont (text (12)); g.drawText (r.detail, t, Justification::centredLeft, true); return;
    }
    if (tab != tabPresets) { g.setColour (active ? colours::accent : colours::ivory); g.setFont (text (14, active)); g.drawText (name, a, Justification::centredLeft, true); return; }
    g.setColour (active ? colours::good : colours::faint.brighter (0.2f)); g.setFont (text (13.5f, true)); g.drawText (r.detail, a.removeFromLeft (34), Justification::centredLeft);
    if (active) { const auto tag = a.removeFromRight (66).toFloat().withSizeKeepingCentre (62, 18); g.setColour (colours::good.withAlpha (0.12f)); g.fillRoundedRectangle (tag, 5); g.setColour (colours::good.withAlpha (0.6f)); g.drawRoundedRectangle (tag, 5, 1); g.setColour (colours::good); g.setFont (caps (9.5f)); g.drawText ("SONANDO", tag, Justification::centred); a.removeFromRight (6); }
    auto t = a.withSizeKeepingCentre (a.getWidth(), 34); g.setColour (colours::ivory); g.setFont (text (14.5f, true)); g.drawText (name, t.removeFromTop (21), Justification::centredLeft, true);
    float x = (float) t.getX(); for (auto c : r.blocks) { if (x + 9 > (float) t.getRight()) break; g.setColour (c.withMultipliedAlpha (0.9f)); g.fillRoundedRectangle (x, (float) t.getY() + 3, 9, 7, 2); x += 12; }
}
String Browser::getTooltipForRow (int i)
{ if (! isPositiveAndBelow (i, (int) rows.size()) || rows[(size_t) i].header) return {}; return tab == tabPresets ? u8 ("Program Change ") + String (rows[(size_t) i].index) : tab == tabBlocks ? u8 ("Arrástralo a la cadena o haz clic para ponerlo al final") : u8 ("Clic: usarla en el bloque elegido. También puedes arrastrarla."); }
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
    if (m.getNumItems() > 0) m.showMenuAsync (PopupMenu::Options().withMousePosition());
}
void Browser::import()
{
    const bool presets = tab == tabPresets; chooser = std::make_unique<FileChooser> ("Importar", File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), presets ? "*.gsc" : "*.nam;*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& c) { StringArray p; for (auto& f : c.getResults()) p.add (f.getFullPathName()); if (! p.isEmpty()) rig.importFiles (p); });
}
} // namespace gsc
