#include "Browser.h"

namespace gsc
{
using namespace juce;

Browser::Browser (Rig& r) : rig (r)
{
    int i = 0; for (auto* n : { "Presets", "NAM", "IR", "Bloques" }) { auto* b = tabs.add (new BarButton (n)); b->quiet = true; b->size = 13.5f; b->onClick = [this, i] { setTab (i); }; addAndMakeVisible (b); ++i; }
    tabs[2]->setTooltip (u8 ("Respuestas de cabina (WAV)"));
    search.setFont (text (14)); search.setTextToShowWhenEmpty ("Buscar", colours::faint); search.setIndents (8, 6); search.onTextChange = [this] { refresh(); }; search.setTitle ("Buscar"); addAndMakeVisible (search);
    list.setModel (this); list.setRowHeight (30); list.setTitle ("Biblioteca"); addAndMakeVisible (list);
    for (auto* b : { &first, &second }) { b->size = 13.5f; addAndMakeVisible (b); }
    setTab (tabPresets);
}
void Browser::setTab (int t)
{
    tab = t; for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == t, dontSendNotification); search.setText ({}, dontSendNotification);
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
            Row r; r.text = e.name; r.detail = String (i); r.index = i; rows.push_back (r);
        }
    }
    else if (tab == tabBlocks) { for (auto& t : blockTypes()) if (t.role != Role::join && match (t.role == Role::split ? "Dos caminos" : u8 (t.name))) { Row r; r.text = t.role == Role::split ? "Dos caminos" : u8 (t.name); r.dot = enamel (t).brighter (0.2f); r.drag = "tipo:" + u8 (t.id); r.detail = {}; rows.push_back (r); } }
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
void Browser::paint (Graphics& g)
{
    g.fillAll (colours::panel); g.setColour (colours::line); g.fillRect (getWidth() - 1, 0, 1, getHeight());
    if (! rows.empty()) return; g.setColour (colours::dim); g.setFont (text (14)); const auto r = list.getBounds().reduced (14).withHeight (120);
    g.drawFittedText (search.getText().isNotEmpty() ? u8 ("Nada coincide con la búsqueda") : tab == tabNam ? u8 ("Aún no tienes capturas. Descarga archivos .nam de TONE3000 y arrástralos a esta ventana.") : u8 ("Aún no tienes respuestas de cabina. Arrastra archivos WAV a esta ventana."), r, Justification::topLeft, 6);
}
void Browser::resized()
{
    auto r = getLocalBounds().reduced (10); auto top = r.removeFromTop (30); const int w = top.getWidth(); const std::array<float, 4> share { 0.29f, 0.19f, 0.16f, 0.29f };
    for (int i = 0; i < 4; ++i) { tabs[i]->setBounds (top.removeFromLeft ((int) ((float) w * share[(size_t) i]))); top.removeFromLeft (w * 7 / 300); }
    r.removeFromTop (8); search.setBounds (r.removeFromTop (32)); r.removeFromTop (6);
    if (first.isVisible()) { auto b = r.removeFromBottom (32); first.setBounds (b.removeFromLeft (b.getWidth() / 2 - 3)); b.removeFromLeft (6); second.setBounds (b); r.removeFromBottom (8); } list.setBounds (r);
}
void Browser::paintListBoxItem (int i, Graphics& g, int w, int h, bool)
{
    if (! isPositiveAndBelow (i, (int) rows.size())) return; const auto& r = rows[(size_t) i];
    if (r.header) { g.setColour (colours::dim); g.setFont (label (13, true)); g.drawText (r.text, 6, 6, w - 12, h - 6, Justification::centredLeft); return; }
    bool active = tab == tabPresets && r.index == rig.currentIndex(); if (r.file != File()) for (auto& s : rig.slots()) active |= s.file.isNotEmpty() && rig.resolve (s.file) == r.file;
    auto a = Rectangle<int> (w, h).reduced (2, 1); if (active) { g.setColour (colours::raised); g.fillRoundedRectangle (a.toFloat(), 4); g.setColour (colours::lamp); g.fillRoundedRectangle (a.removeFromLeft (3).toFloat(), 1.5f); }
    a = Rectangle<int> (w, h).reduced (10, 0); if (! r.dot.isTransparent()) { g.setColour (r.dot); g.fillRoundedRectangle (a.removeFromLeft (12).withSizeKeepingCentre (12, 12).toFloat(), 3); a.removeFromLeft (9); }
    if (r.detail.isNotEmpty()) { g.setColour (colours::faint); g.setFont (label (12.5f)); g.drawText (r.detail, a.removeFromRight (26), Justification::centredRight); }
    g.setColour (active ? colours::lamp : colours::ivory); g.setFont (text (14.5f)); g.drawText (r.text + (active && tab == tabPresets && rig.isModified() ? " *" : ""), a, Justification::centredLeft, true);
}
String Browser::getTooltipForRow (int i)
{ if (! isPositiveAndBelow (i, (int) rows.size()) || rows[(size_t) i].header) return {}; return tab == tabPresets ? u8 ("Program Change ") + rows[(size_t) i].detail : tab == tabBlocks ? u8 ("Arrástralo a la pedalera o haz clic para ponerlo al final") : u8 ("Clic: usarla en el bloque elegido. También puedes arrastrarla."); }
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
