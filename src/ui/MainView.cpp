#include "MainView.h"

namespace gsc
{
using namespace juce;

MainView::MainView (Rig& r, AudioDeviceManager* d) : rig (r), devices (d), browser (r), chain (r), panel (r, d != nullptr), tuner (r, feed), stage (r, feed)
{
    setLookAndFeel (&look); setWantsKeyboardFocus (true); tips = std::make_unique<TooltipWindow> (this, 700);
    for (Component* c : { (Component*) &browser, (Component*) &chain, (Component*) &panel, (Component*) &previous, (Component*) &next, (Component*) &save, (Component*) &tempo, (Component*) &tune, (Component*) &onStageButton }) addAndMakeVisible (c);
    addChildComponent (tuner); addChildComponent (stage);
    if (devices != nullptr) { audio = std::make_unique<AudioPanel> (rig, *devices); addChildComponent (*audio); addAndMakeVisible (record); addAndMakeVisible (audioButton); addChildComponent (enable); audio->onClose = [this] { setPage (Page::rig); }; }
    for (int i = 0; i < kScenes; ++i) { auto& b = scenes[(size_t) i]; b = std::make_unique<SceneButton> (rig, i); b->onClick = [this, i] { rig.selectScene (i); }; b->onMenu = [this, i] { sceneMenu (i); }; addAndMakeVisible (*b); }
    previous.size = next.size = 24; previous.onClick = [this] { rig.step (-1); }; next.onClick = [this] { rig.step (1); }; save.onClick = [this] { if (! rig.save()) askSave(); }; save.setTooltip (u8 ("Ctrl+S. Con otro nombre: Ctrl+Mayús+S"));
    tempo.onClick = [this] { rig.tap(); }; tempo.setTooltip ("Pulsa varias veces al ritmo para marcar el tempo"); tune.onClick = [this] { setPage (current == Page::tuner ? Page::rig : Page::tuner); }; tune.setTooltip ("Tecla T"); onStageButton.onClick = [this] { setPage (Page::stage); }; onStageButton.setTooltip ("Vista grande para tocar. F11");
    record.lit = colours::danger; record.setTooltip ("Graba la salida en Documentos/GuitarraSC/Grabaciones"); record.onClick = [this] { toggleRecord(); }; audioButton.onClick = [this] { setPage (current == Page::audio ? Page::rig : Page::audio); }; enable.onClick = [this] { rig.engine.inputEnabled = true; resized(); repaint(); };
    chain.onSelect = [this] (Selection s) { selection = s; if (current == Page::tuner) setPage (Page::rig); panel.show (s); }; panel.onOpenAudio = [this] { setPage (Page::audio); };
    tuner.onClose = [this] { setPage (Page::rig); }; stage.onClose = [this] { setPage (Page::rig); };
    browser.onFile = [this] (FileKind k, const File& f) { useFile (k, f); }; browser.onType = [this] (const String& t) { if (const auto uid = rig.addBlock (t, (int) rig.slots().size())) { selection = { Selection::Kind::block, uid }; chain.select (selection); panel.show (selection); } };
    rig.onTunerToggle = [this] { setPage (current == Page::tuner ? Page::rig : Page::tuner); }; rig.addListener (this); chainChanged(); presetChanged(); setSize (1240, 780); startTimerHz (30);
}
MainView::~MainView() { rig.onTunerToggle = nullptr; rig.engine.tunerMute = false; rig.removeListener (this); setLookAndFeel (nullptr); }

void MainView::setPage (Page p)
{
    const bool wasStage = current == Page::stage; current = p; const bool main = p == Page::rig || p == Page::tuner;
    rig.engine.tunerMute = p == Page::tuner && (rig.settings() == nullptr || rig.settings()->getBoolValue ("afinar_en_silencio", true)); if (p != Page::audio) rig.cancelLearn();
    panel.setVisible (p == Page::rig); tuner.setVisible (p == Page::tuner); stage.setVisible (p == Page::stage); chain.setVisible (main); browser.setVisible (main); if (audio) audio->setVisible (p == Page::audio);
    tune.setToggleState (p == Page::tuner, dontSendNotification); audioButton.setToggleState (p == Page::audio, dontSendNotification); if (p == Page::stage) stage.refresh(); enable.setVisible (audio != nullptr && main && ! rig.engine.inputEnabled); resized(); repaint(); if (onStage && wasStage != (p == Page::stage)) onStage (p == Page::stage);
    if (isShowing()) grabKeyboardFocus();
}

void MainView::chainChanged()
{
    if (selection.kind == Selection::Kind::block && rig.find (selection.uid) == nullptr) selection = {};
    if (selection.kind == Selection::Kind::none && ! rig.slots().empty()) { auto best = rig.slots().front().uid; for (auto& s : rig.slots()) if (s.type->group == Group::amp) { best = s.uid; break; } selection = { Selection::Kind::block, best }; }
    if (current != Page::stage) resized(); chain.rebuild(); chain.select (selection); panel.show (selection); stage.refresh(); browser.refresh();
}
void MainView::presetChanged()
{
    for (auto& b : scenes) b->refresh(); tempo.setButtonText (String (roundToInt (rig.bpm())) + " BPM");
    browser.refresh(); stage.refresh(); repaint (getLocalBounds().removeFromTop (60));
}
void MainView::say (const String& s) { message = s; messageTicks = 150; repaint(); }

void MainView::timerCallback()
{
    ++ticks; if (chain.isVisible()) chain.poll(); if (panel.isVisible()) panel.poll(); if (tuner.isVisible() && ticks % 2 == 0) tuner.poll(); if (stage.isVisible() && ticks % 2 == 0) stage.poll(); if (audio && audio->isVisible() && ticks % 10 == 0) audio->poll();
    if (messageTicks > 0 && --messageTicks == 0) repaint();
    if (ticks % 8 == 0) if (const auto t = String (roundToInt (rig.bpm())) + " BPM"; t != tempo.getButtonText()) { tempo.setButtonText (t); stage.refresh(); }      // en un DAW, el tempo lo marca el proyecto
    if (ticks % 15 == 0) { const int cpu = roundToInt (rig.engine.load * 100); if (cpu != shownCpu) { shownCpu = cpu; repaint (cpuBox); } if (audio) { const bool need = ! rig.engine.inputEnabled && (current == Page::rig || current == Page::tuner); if (need != enable.isVisible()) { enable.setVisible (need); resized(); repaint(); } } }
    if (rig.engine.isRecording()) { if (++recordTicks % 15 == 0) { const int s = recordTicks / 30; record.setButtonText (String (s / 60) + ":" + String (s % 60).paddedLeft ('0', 2)); } }
}

void MainView::resized()
{
    if (current == Page::stage) { stage.setBounds (getLocalBounds()); for (auto* c : getChildren()) if (c != &stage && c != tips.get()) c->setTopLeftPosition (-4000, 0); return; }
    auto r = getLocalBounds(); auto top = r.removeFromTop (60).reduced (12, 13); const bool tight = getWidth() < 1200; top.removeFromLeft (tight ? 34 : 124); const int gap = 5; const auto fit = [tight] (int w) { return tight ? w * 86 / 100 : w; };
    previous.setBounds (top.removeFromLeft (32)); top.removeFromLeft (gap); auto right = top;
    cpuBox = right.removeFromRight (58); if (audio) { audioButton.setBounds (right.removeFromRight (fit (64))); right.removeFromRight (gap); record.setBounds (right.removeFromRight (fit (70))); right.removeFromRight (gap); }
    onStageButton.setBounds (right.removeFromRight (fit (88))); right.removeFromRight (gap); tune.setBounds (right.removeFromRight (fit (82))); right.removeFromRight (gap); tempo.setBounds (right.removeFromRight (fit (82))); right.removeFromRight (14);
    save.setBounds (right.removeFromRight (fit (78))); right.removeFromRight (gap); next.setBounds (right.removeFromRight (32)); right.removeFromRight (gap); nameBox = right;
    if (audio) audio->setBounds (r); browser.setBounds (r.removeFromLeft (std::clamp (getWidth() / 5, 214, 270)));
    if (current != Page::audio) { auto bar = r.removeFromTop (44).reduced (10, 5); const int w = bar.getWidth() / kScenes; for (auto& b : scenes) b->setBounds (bar.removeFromLeft (w).reduced (2, 0)); } else for (auto& b : scenes) b->setTopLeftPosition (-4000, 0);
    banner = {}; if (enable.isVisible()) { banner = r.removeFromTop (44); enable.setBounds (banner.reduced (10, 6).removeFromRight (140)); }
    const bool forked = std::any_of (rig.slots().begin(), rig.slots().end(), [] (auto& s) { return s.type->role == Role::split; });      // dos filas piden más alto
    chain.setBounds (r.removeFromTop (forked ? std::clamp (r.getHeight() * 44 / 100, 190, 320) : std::clamp (r.getHeight() * 34 / 100, 170, 260))); panel.setBounds (r); tuner.setBounds (r);
}

void MainView::paint (Graphics& g)
{
    g.fillAll (colours::stage); if (current == Page::stage) return; auto top = getLocalBounds().removeFromTop (60); g.setColour (colours::panel); g.fillRect (top); g.setColour (colours::line); g.fillRect (top.removeFromBottom (1));
    g.setFont (label (21, true)); int w = 0; if (getWidth() >= 1200) { g.setColour (colours::ivory); g.drawText ("Guitarra", 16, 0, 90, 60, Justification::centredLeft); w = GlyphArrangement::getStringWidthInt (label (21, true), "Guitarra"); } g.setColour (colours::lamp); g.drawText ("SC", 16 + w + 2, 0, 40, 60, Justification::centredLeft);
    const auto n = nameBox.toFloat(); g.setColour (colours::deck); g.fillRoundedRectangle (n, 5); g.setColour (colours::ivory); g.setFont (label (18, true)); auto inner = nameBox.reduced (12, 0);
    const bool wide = nameBox.getWidth() > 260; g.drawText (rig.name() + (rig.isModified() ? " *" : ""), inner.withTrimmedRight (wide && rig.group().isNotEmpty() ? 96 : 0), Justification::centredLeft, true); if (wide) { g.setColour (colours::faint); g.setFont (text (13)); g.drawText (rig.group(), inner.removeFromRight (92), Justification::centredRight, true); }
    g.setColour (rig.engine.load > 0.7f ? colours::danger : colours::dim); g.setFont (label (13)); g.drawText ("CPU " + String (std::max (0, shownCpu)) + "%", cpuBox, Justification::centredRight);
    if (! banner.isEmpty() && current != Page::audio) { g.setColour (Colour (0xff3a2c14)); g.fillRect (banner); g.setColour (colours::ivory); g.setFont (text (14)); g.drawFittedText (u8 ("La entrada está apagada para evitar acoples con el micrófono. Conecta audífonos, elige tu interfaz en Audio y actívala."), banner.reduced (14, 0).withTrimmedRight (150), Justification::centredLeft, 2, 0.85f); }
}

bool MainView::keyPressed (const KeyPress& k)
{
    if (k == KeyPress ('s', ModifierKeys::ctrlModifier, 0)) { if (! rig.save()) askSave(); return true; } if (k == KeyPress ('s', ModifierKeys::ctrlModifier | ModifierKeys::shiftModifier, 0)) { askSave(); return true; }
    if (k.isKeyCode (KeyPress::escapeKey) && current != Page::rig) { setPage (Page::rig); return true; } if (k.isKeyCode (KeyPress::F11Key)) { setPage (current == Page::stage ? Page::rig : Page::stage); return true; }
    if (k.getModifiers().isAnyModifierKeyDown()) return false; const auto c = CharacterFunctions::toLowerCase (k.getTextCharacter()); if (c >= '1' && c <= '8') { if (current == Page::stage) rig.pressFoot ((int) (c - '1')); else rig.selectScene ((int) (c - '1')); return true; } if (c == 'm' && current == Page::stage) { rig.setFootMode ((FootMode) (((int) rig.footMode() + 1) % 3)); return true; } if (c == 't') { setPage (current == Page::tuner ? Page::rig : Page::tuner); return true; }
    if (k.isKeyCode (KeyPress::pageDownKey)) { rig.step (1); return true; } if (k.isKeyCode (KeyPress::pageUpKey)) { rig.step (-1); return true; } return false;
}

void MainView::askSave()
{
    dialog = std::make_unique<AlertWindow> ("Guardar preset", u8 ("Se guarda en Documentos/GuitarraSC/Presets."), MessageBoxIconType::NoIcon, this); dialog->setLookAndFeel (&look); dialog->addTextEditor ("nombre", rig.name(), "Nombre"); dialog->addTextEditor ("grupo", rig.group(), "Grupo (opcional)");
    dialog->addButton ("Guardar", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancelar", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<MainView> (this)] (int ok) { if (safe == nullptr || safe->dialog == nullptr) return; const auto name = safe->dialog->getTextEditorContents ("nombre"), group = safe->dialog->getTextEditorContents ("grupo"); if (ok == 1 && safe->rig.saveAs (name, group)) safe->say ("Preset guardado: " + safe->rig.name()); MessageManager::callAsync ([safe] { if (safe) safe->dialog.reset(); }); }), false);
}
void MainView::sceneMenu (int i)
{
    PopupMenu m; m.addSectionHeader ("Escena " + Rig::sceneLetter (i)); m.addItem (u8 ("Cambiar nombre…"), [this, i] { askSceneName (i); });
    if (i != rig.scene()) { m.addItem (u8 ("Copiar aquí la escena ") + Rig::sceneLetter (rig.scene()), [this, i] { rig.copySceneTo (i); }); m.addItem ("Vaciar", rig.sceneUsed (i), false, [this, i] { rig.clearScene (i); }); }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (*scenes[(size_t) i]));
}
void MainView::askSceneName (int i)
{
    dialog = std::make_unique<AlertWindow> ("Escena " + Rig::sceneLetter (i), "Por ejemplo: Intro, Verso, Coro, Puente.", MessageBoxIconType::NoIcon, this); dialog->setLookAndFeel (&look); dialog->addTextEditor ("nombre", rig.sceneName (i), "Nombre");
    dialog->addButton ("Aceptar", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancelar", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<MainView> (this), i] (int ok) { if (safe == nullptr || safe->dialog == nullptr) return; if (ok == 1) safe->rig.setSceneName (i, safe->dialog->getTextEditorContents ("nombre")); MessageManager::callAsync ([safe] { if (safe) safe->dialog.reset(); }); }), false);
}
void MainView::toggleRecord()
{
    auto& e = rig.engine; if (e.isRecording()) { e.stopRecording(); record.setToggleState (false, dontSendNotification); record.setButtonText ("Grabar"); say (u8 ("Grabación guardada en Documentos/GuitarraSC/Grabaciones")); return; }
    const auto f = rig.libraryFolder().getChildFile ("Grabaciones").getChildFile (Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + " " + File::createLegalFileName (rig.name()) + ".wav"); recordTicks = 0; if (e.startRecording (f)) record.setToggleState (true, dontSendNotification); else say (u8 ("No se pudo crear el archivo de grabación"));
}
void MainView::useFile (FileKind kind, const File& f)
{
    const Slot* target = nullptr; if (auto* s = rig.find (selection.uid); s != nullptr && selection.kind == Selection::Kind::block && s->type->file == kind) target = s; if (target == nullptr) for (auto& s : rig.slots()) if (s.type->file == kind) { target = &s; break; }
    std::uint32_t uid = target != nullptr ? target->uid : 0; if (target != nullptr) rig.setFile (uid, f);
    else { int at = (int) rig.slots().size(); for (int i = (int) rig.slots().size(); --i >= 0;) { const auto g = rig.slots()[(size_t) i].type->group; if (g == Group::cab || g == Group::time) at = i; if (kind == FileKind::ir && g == Group::amp) { at = i + 1; break; } } if (kind == FileKind::reference) at = (int) rig.slots().size(); if (const int close = rig.section (at).second; close >= 0) at = close + 1; uid = rig.addBlock (kind == FileKind::nam ? "nam" : kind == FileKind::reference ? "igualar" : "cabina", at, f); }
    if (uid != 0) { selection = { Selection::Kind::block, uid }; chain.select (selection); panel.show (selection); }
}
void MainView::filesDropped (const StringArray& paths, int x, int y)
{
    // Un WAV es una cabina, salvo que caiga sobre un Igualador o que ese sea el bloque abierto en el panel.
    const auto p = chain.getLocalPoint (this, Point<int> (x, y)); const bool onChain = chain.isVisible() && chain.contains (p); auto* open = selection.kind == Selection::Kind::block ? rig.find (selection.uid) : nullptr;
    const auto target = onChain ? chain.kindAt (p) : open != nullptr ? open->type->file : FileKind::none; const auto audioAs = target == FileKind::reference ? FileKind::reference : FileKind::ir;
    Array<File> got; const int n = rig.importFiles (paths, &got, audioAs); if (n == 0) { say (u8 ("GuitarraSC abre archivos .nam, .wav, .aif, .flac, .mp3 y .gsc")); return; }
    if (got.size() == 1) { if (onChain) chain.dropFiles (got, p); else { const auto kind = *Rig::kindOf (got[0]); useFile (kind == FileKind::ir ? audioAs : kind, got[0]); } } else say (String (n) + " archivos agregados a tu biblioteca");
}
} // namespace gsc
