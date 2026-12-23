#include "MainView.h"

namespace gsc
{
using namespace juce;

int NameButton::naturalWidth() const { const auto code = presetCode (rig.currentIndex()); return GlyphArrangement::getStringWidthInt (title (27), shown()) + (code.isNotEmpty() ? GlyphArrangement::getStringWidthInt (gsc::text (16, true), code) + 28 : 0) + 48; }
void NameButton::paintButton (Graphics& g, bool over, bool)
{
    auto r = getLocalBounds(); if (over || showsFocus (*this)) { glass (g, r.toFloat(), 11, Colours::white, 0.6f); if (showsFocus (*this)) { g.setColour (colours::accent); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 11, 1); } }
    r.reduce (8, 0); const auto code = presetCode (rig.currentIndex()), name = shown(); if (code.isNotEmpty()) { const auto key = sceneColour (rig.scene()); const auto tag = r.removeFromLeft (GlyphArrangement::getStringWidthInt (gsc::text (16, true), code) + 16).toFloat().withSizeKeepingCentre ((float) GlyphArrangement::getStringWidthInt (gsc::text (16, true), code) + 16, 26); r.removeFromLeft (12); glass (g, tag, 8, key, 1.8f); g.setColour (key.interpolatedWith (Colours::white, 0.45f)); g.setFont (gsc::text (16, true)); g.drawText (code, tag, Justification::centred); } g.setFont (title (27));
    const auto arrow = r.removeFromRight (20).toFloat(); g.setColour (colours::ivory); const int w = std::min (r.getWidth(), GlyphArrangement::getStringWidthInt (title (27), name) + 4); g.drawFittedText (name, r.withWidth (w), Justification::centredLeft, 1, 0.7f);
    g.setColour (colours::faint.brighter (0.3f)); g.strokePath (iconPath (Icon::chevronDown, Rectangle<float> (13, 13).withCentre ({ std::min (arrow.getCentreX(), (float) (r.getX() + w) + 12), arrow.getCentreY() + 2 })), PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
}

MainView::MainView (Rig& r, AudioDeviceManager* d) : rig (r), devices (d), browser (r), chain (r), panel (r, d != nullptr), board (r, false), inCard (r, true), outCard (r, false), modes (r), tuner (r, feed), stage (r, feed), name (r)
{
    setMotion (remembered ("luces_en_movimiento", true)); setLookAndFeel (&look); setOpaque (true); setWantsKeyboardFocus (true); key = sceneColour (rig.scene()); fill = ambientFill(); addMouseListener (this, true); tips = std::make_unique<TooltipWindow> (this, 700); libraryOpen = remembered ("biblioteca_abierta", false); boardShown = remembered ("pedalera_visible", true);
    for (Component* c : std::initializer_list<Component*> { &browser, &chain, &panel, &board, &inCard, &outCard, &modes, &name, &library, &save, &tune, &tempo, &previous, &next, &live, &fold }) addAndMakeVisible (c);
    addChildComponent (tuner); addChildComponent (stage);
    if (devices != nullptr) { audio = std::make_unique<AudioPanel> (rig, *devices); addChildComponent (*audio); addAndMakeVisible (record); addAndMakeVisible (audioButton); addChildComponent (enable); audio->onClose = [this] { setPage (Page::rig); }; }
    for (int i = 0; i < kScenes; ++i) { auto& b = scenes[(size_t) i]; b = std::make_unique<SceneButton> (rig, i); b->onClick = [this, i] { rig.selectScene (i); }; b->onMenu = [this, i] { sceneMenu (i, scenes[(size_t) i]->getScreenBounds()); }; addAndMakeVisible (*b); }
    for (auto* b : { &save, &tune, &record, &audioButton }) { b->quiet = true; b->size = 15; } library.size = live.size = fold.size = 13; previous.size = next.size = 13; live.outlined = true; live.lit = colours::good; enable.outlined = true; enable.lit = colours::warn;
    name.onClick = library.onClick = browser.onClose = [this] { setLibrary (! libraryOpen); }; previous.onClick = [this] { rig.step (-1); }; next.onClick = [this] { rig.step (1); }; save.onClick = [this] { if (! rig.save()) askSave(); };
    tempo.led = 0; tempo.onClick = [this] { rig.tap(); beatLight (rig.bpm(), true); }; tempo.setTooltip ("Pulsa varias veces al ritmo para marcar el tempo"); tune.onClick = [this] { setPage (current == Page::tuner ? Page::rig : Page::tuner); }; live.onClick = [this] { setPage (Page::stage); };
    fold.onClick = [this] { boardShown = ! boardShown; if (rig.settings() != nullptr) rig.settings()->setValue ("pedalera_visible", boardShown); resized(); repaint(); };
    record.lit = colours::danger; record.onClick = [this] { toggleRecord(); }; audioButton.onClick = [this] { setPage (current == Page::audio ? Page::rig : Page::audio); }; enable.onClick = [this] { rig.engine.inputEnabled = true; resized(); repaint(); };
    chain.onSelect = [this] (Selection s) { choose (s); }; panel.onOpenAudio = [this] { setPage (Page::audio); }; panel.onClose = [this] { choose ({}); }; panel.onStep = [this] (int dir) { chain.step (dir); };
    inCard.onOpen = [this] { choose ({ Selection::Kind::input }); }; outCard.onOpen = [this] { choose ({ Selection::Kind::output }); }; tuner.onClose = [this] { setPage (Page::rig); }; stage.onClose = [this] { setPage (Page::rig); }; board.onSceneMenu = stage.board.onSceneMenu = [this] (int i, Rectangle<int> area) { sceneMenu (i, area); };
    browser.onFile = [this] (FileKind k, const File& f) { useFile (k, f); }; browser.onType = [this] (const String& t) { if (const auto uid = rig.addBlock (t, (int) rig.slots().size())) choose ({ Selection::Kind::block, uid }); };
    rig.onTunerToggle = [this] { setPage (current == Page::tuner ? Page::rig : Page::tuner); }; rig.addListener (this); chainChanged(); presetChanged(); setSize (1240, 780); startTimerHz (30);
}
MainView::~MainView() { rig.onTunerToggle = nullptr; rig.engine.tunerMute = false; rig.removeListener (this); setLookAndFeel (nullptr); }

void MainView::setPage (Page p)
{
    const bool wasStage = current == Page::stage; current = p;
    rig.engine.tunerMute = p == Page::tuner && (rig.settings() == nullptr || rig.settings()->getBoolValue ("afinar_en_silencio", true)); if (p != Page::audio) rig.cancelLearn();
    tune.setToggleState (p == Page::tuner, dontSendNotification); audioButton.setToggleState (p == Page::audio, dontSendNotification); if (p == Page::stage) stage.refresh(); resized(); repaint(); if (onStage && wasStage != (p == Page::stage)) onStage (p == Page::stage);
    if (isShowing()) grabKeyboardFocus();
}
void MainView::setLibrary (bool open, int tab) { libraryOpen = open; if (tab >= 0) browser.openTab (tab); if (rig.settings() != nullptr) rig.settings()->setValue ("biblioteca_abierta", open); if (current != Page::rig && open) setPage (Page::rig); resized(); repaint(); }
void MainView::choose (Selection s)
{
    if (s.kind == Selection::Kind::block && rig.find (s.uid) == nullptr) s = {}; selection = s; chain.select (s); panel.show (s); inCard.setSelected (s.kind == Selection::Kind::input); outCard.setSelected (s.kind == Selection::Kind::output); resized(); repaint();
}

void MainView::chainChanged() { chain.rebuild(); choose (selection); stage.refresh(); board.repaint(); browser.refresh(); }
void MainView::presetChanged()
{
    for (auto& b : scenes) b->refresh(); tempo.setButtonText (String (roundToInt (rig.bpm())) + " BPM"); modes.refresh(); board.repaint(); browser.refresh(); stage.refresh(); if (current != Page::stage) resized(); repaint();
}
Colour MainView::ambientFill() const { if (selection.kind == Selection::Kind::block) if (auto* s = const_cast<Rig&> (rig).find (selection.uid); s != nullptr && s->type->role == Role::normal) return glow (*s->type); return modeColour (rig.footMode()); }
void MainView::say (const String& s) { message = s; messageTicks = 150; repaint(); }

void MainView::timerCallback()
{
    ++ticks; if (chain.isVisible()) chain.poll(); if (panel.isVisible()) panel.poll(); if (board.isVisible()) board.poll(); if (inCard.isVisible()) { inCard.poll(); outCard.poll(); } if (tuner.isVisible() && ticks % 2 == 0) tuner.poll(); if (stage.isVisible() && ticks % 2 == 0) stage.poll(); if (audio && audio->isVisible() && ticks % 10 == 0) audio->poll();
    if (messageTicks > 0 && --messageTicks == 0) repaint();
    if (const float b = beatLight (rig.bpm()); std::abs (b - tempo.led) > 0.03f || (b == 0 && tempo.led != 0)) { tempo.led = b; tempo.repaint(); }
    {   // Al cambiar de escena o de bloque, la sala pasa de un color al otro en un instante, sin saltar.
        const auto wantKey = sceneColour (rig.scene()), wantFill = ambientFill(); const auto near_ = [] (Colour a, Colour b) { return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()) < 14; };
        if (key != wantKey || fill != wantFill) { key = calm() || near_ (key, wantKey) ? wantKey : key.interpolatedWith (wantKey, 0.28f); fill = calm() || near_ (fill, wantFill) ? wantFill : fill.interpolatedWith (wantFill, 0.28f); if (current != Page::stage) repaint(); }
    }
    if (ticks % 8 == 0) if (const auto t = String (roundToInt (rig.bpm())) + " BPM"; t != tempo.getButtonText()) tempo.setButtonText (t);      // en un DAW, el tempo lo marca el proyecto
    if (ticks % 15 == 0)
    {
        double ms = 0; if (devices != nullptr) if (auto* d = devices->getCurrentAudioDevice()) ms = 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) / std::max (1.0, d->getCurrentSampleRate());
        if (const int cpu = roundToInt (rig.engine.load * 100); cpu != shownCpu || std::abs (ms - latency) > 0.05) { shownCpu = cpu; latency = ms; repaint (loadBox); }
        if (audio && current == Page::rig && enable.isVisible() == rig.engine.inputEnabled) { resized(); repaint(); }
    }
    if (rig.engine.isRecording()) { if (++recordTicks % 15 == 0) { const int s = recordTicks / 30; record.setButtonText (String (s / 60) + ":" + String (s % 60).paddedLeft ('0', 2)); } }
}

void MainView::resized()
{
    const bool main = current == Page::rig, playing = current == Page::stage; tuner.setVisible (current == Page::tuner); stage.setVisible (playing); if (audio) audio->setVisible (current == Page::audio);
    for (Component* c : std::initializer_list<Component*> { &chain, &name, &previous, &next, &live, &fold, &modes }) c->setVisible (main); for (auto& b : scenes) b->setVisible (main); for (Component* c : std::initializer_list<Component*> { &library, &save, &tune, &tempo }) c->setVisible (! playing); if (audio) { record.setVisible (! playing); audioButton.setVisible (! playing); }
    browser.setVisible (main && libraryOpen); panel.setVisible (main && selection.kind != Selection::Kind::none); board.setVisible (main && boardOpen()); enable.setVisible (main && audio != nullptr && ! rig.engine.inputEnabled); inCard.setVisible (false); outCard.setVisible (false); library.setToggleState (libraryOpen && main, dontSendNotification);
    if (playing) { stage.setBounds (getLocalBounds()); return; }

    // Barra: marca, biblioteca y herramientas.
    auto r = getLocalBounds(); auto top = r.removeFromTop (46).reduced (14, 7); logo = top.removeFromLeft (108); library.setBounds (top.removeFromLeft (108)); const auto tool = [&top] (Component& c, int w) { c.setBounds (top.removeFromRight (w)); top.removeFromRight (4); };
    if (audio) { tool (audioButton, 36); tool (record, record.getToggleState() ? 78 : 36); } tool (tune, 36); tool (save, 36); top.removeFromRight (6); tool (tempo, 88); headerBox = boardHead = banner = loadBox = {};
    if (current == Page::tuner) { tuner.setBounds (r); return; } if (current == Page::audio) { if (audio) audio->setBounds (r); return; }

    // Cabecera: preset, escenas y carga.
    if (libraryOpen) browser.setBounds (r.removeFromLeft (std::clamp (getWidth() * 23 / 100, 252, 310))); headerBox = r.removeFromTop (54); auto h = headerBox.reduced (12, 0); const bool wide = r.getWidth() >= 1000;
    loadBox = h.removeFromRight (wide ? (latency > 0 ? 236 : 138) : 96); h.removeFromRight (12); auto strip = h.removeFromRight (kScenes * 33).withSizeKeepingCentre (kScenes * 33, 30); for (auto& b : scenes) b->setBounds (strip.removeFromLeft (33).withTrimmedRight (3)); h.removeFromRight (70); h.removeFromRight (wide ? 6 : 0);
    auto left = h.withSizeKeepingCentre (h.getWidth(), 38); name.setBounds (left.removeFromLeft (std::min (name.naturalWidth(), left.getWidth() - 72))); left.removeFromLeft (6); previous.setBounds (left.removeFromLeft (30).withSizeKeepingCentre (30, 30)); left.removeFromLeft (4); next.setBounds (left.removeFromLeft (30).withSizeKeepingCentre (30, 30));
    if (enable.isVisible()) { banner = r.removeFromTop (46).reduced (12, 3); enable.setBounds (banner.reduced (6, 5).removeFromRight (140)); }

    // Abajo, la pedalera o el panel de lo elegido.
    const bool open = selection.kind != Selection::Kind::none; auto lower = r.removeFromBottom (open || boardShown ? std::clamp (r.getHeight() / 2, 286, 470) : 48);
    if (open) { panel.setBounds (lower); for (Component* c : std::initializer_list<Component*> { &live, &fold, &modes }) c->setVisible (false); }
    else
    {
        boardHead = lower.removeFromTop (46); auto b = boardHead.reduced (14, 7); fold.setButtonText (boardShown ? "Ocultar" : "Mostrar"); fold.icon = boardShown ? Icon::chevronDown : Icon::chevronUp; fold.setBounds (b.removeFromRight (98)); b.removeFromRight (7); live.setBounds (b.removeFromRight (98)); b.removeFromRight (7); modes.setBounds (b.removeFromRight (252));
        if (boardShown) board.setBounds (lower.reduced (10, 0).withTrimmedTop (2).withTrimmedBottom (9));
    }
    // Arriba, la cadena con sus niveles; si no caben, los vúmetros pasan a la entrada y la salida.
    const bool cards = r.getWidth() >= 1000; chain.showMeters (! cards); if (cards) { r.reduce (12, 0); inCard.setVisible (true); outCard.setVisible (true); inCard.setBounds (r.removeFromLeft (96).withTrimmedTop (4).withTrimmedBottom (10)); outCard.setBounds (r.removeFromRight (96).withTrimmedTop (4).withTrimmedBottom (10)); } chain.setBounds (r);
}

void MainView::paint (Graphics& g)
{
    if (current == Page::stage) { g.fillAll (colours::deck); return; } backdrop.paint (g, getLocalBounds(), key, fill, current == Page::rig ? 1.0f : 0.55f);
    const auto top = Rectangle<float> (0, 0, (float) getWidth(), 46); g.setColour (Colours::white.withAlpha (0.028f)); g.fillRect (top); if (rig.engine.isRecording()) { bloom (g, { (float) record.getBounds().getCentreX(), 46 }, 260, 60, colours::danger, 0.35f); g.setColour (colours::danger.withAlpha (0.75f)); } else g.setColour (Colours::white.withAlpha (0.075f)); g.fillRect (top.withTop (45));
    g.setFont (text (17, true)); g.setColour (colours::ivory); g.drawText ("Guitarra", logo, Justification::centredLeft); g.setColour (key.interpolatedWith (Colours::white, 0.2f)); g.drawText ("SC", logo.withTrimmedLeft (GlyphArrangement::getStringWidthInt (text (17, true), "Guitarra") + 1), Justification::centredLeft);
    if (messageTicks > 0) { const auto room = Rectangle<int>::leftTopRightBottom (library.getRight() + 14, 0, tempo.getX() - 12, 45); const int w = std::min (room.getWidth(), GlyphArrangement::getStringWidthInt (text (14), message) + 36); const auto pill = room.withSizeKeepingCentre (w, 30); glass (g, pill.toFloat(), 15, colours::accent, 1.6f); g.setColour (colours::ivory); g.setFont (text (14)); g.drawFittedText (message, pill.reduced (12, 0), Justification::centred, 1, 0.8f); }
    if (current != Page::rig) return;
    { const auto scene = rig.sceneName (rig.scene()); const auto area = Rectangle<int>::leftTopRightBottom (next.getRight() + 8, headerBox.getY(), scenes[0]->getX() - 10, headerBox.getBottom()); if (area.getWidth() > 44) { g.setColour (key.interpolatedWith (Colours::white, 0.25f)); g.setFont (text (15, true)); g.drawFittedText (scene, area, Justification::centredRight, 1, 0.75f); } }
    {
        auto b = loadBox; const bool hot = rig.engine.load > 0.7f; g.setFont (caps (11)); g.setColour (colours::faint.brighter (0.2f)); g.drawText ("CPU", b.removeFromLeft (34), Justification::centredLeft); if (loadBox.getWidth() > 100) { auto bar = b.removeFromLeft (50).toFloat().withSizeKeepingCentre (50, 4); ledBar (g, bar, colours::accent, 0); ledBar (g, bar.withWidth (std::max (4.0f, 50 * std::min (1.0f, (float) shownCpu / 100))), hot ? colours::danger : colours::accent, hot ? 1.0f : 0.75f); }
        g.setColour (hot ? colours::danger : colours::ivory); g.setFont (text (14, true)); g.drawText (String (shownCpu) + " %", b.removeFromLeft (46), Justification::centredRight); if (b.getWidth() > 90) { b.removeFromLeft (14); g.setFont (caps (11)); g.setColour (colours::faint.brighter (0.2f)); g.drawText ("LAT", b.removeFromLeft (30), Justification::centredLeft); g.setColour (colours::ivory); g.setFont (text (14, true)); g.drawText (String (latency, 1) + " ms", b, Justification::centredLeft); }
    }
    if (! boardHead.isEmpty())
    {
        const auto area = getLocalBounds().withLeft (boardHead.getX()).withTop (boardHead.getY()); sheet (g, area.toFloat(), modeColour (rig.footMode())); g.setColour (colours::dim); g.setFont (caps (11.5f)); g.drawText ("PEDALERA", boardHead.withTrimmedLeft (22), Justification::centredLeft);
    }
    if (! banner.isEmpty()) { glass (g, banner.toFloat(), 12, colours::warn, 1.5f); shine (g, banner.toFloat(), 12, banner.getTopLeft().toFloat(), 420, 70, colours::warn, 0.20f); g.setColour (colours::ivory); g.setFont (text (13.5f)); g.drawFittedText (u8 ("La entrada está apagada para evitar acoples con el micrófono. Conecta audífonos, elige tu interfaz en Audio y actívala."), banner.reduced (14, 0).withTrimmedRight (146), Justification::centredLeft, 2, 0.85f); }
}

bool MainView::keyPressed (const KeyPress& k)
{
    if (k.isKeyCode (KeyPress::tabKey)) { setKeyboardNavigation (true); return false; }
    if (k == KeyPress ('s', ModifierKeys::ctrlModifier, 0)) { if (! rig.save()) askSave(); return true; } if (k == KeyPress ('s', ModifierKeys::ctrlModifier | ModifierKeys::shiftModifier, 0)) { askSave(); return true; }
    if (k.isKeyCode (KeyPress::escapeKey)) { if (current != Page::rig) { setPage (Page::rig); return true; } if (selection.kind != Selection::Kind::none) { choose ({}); return true; } return false; }
    if (k.isKeyCode (KeyPress::F11Key)) { setPage (current == Page::stage ? Page::rig : Page::stage); return true; }
    if (k.isKeyCode (KeyPress::pageDownKey)) { rig.step (1); return true; } if (k.isKeyCode (KeyPress::pageUpKey)) { rig.step (-1); return true; }
    if (k.getModifiers().isAnyModifierKeyDown()) return false; const auto c = CharacterFunctions::toLowerCase (k.getTextCharacter()); const bool feet = current == Page::stage || (current == Page::rig && boardOpen());      // con los pulsadores a la vista, los números los pisan
    if (c >= '1' && c <= '8') { if (feet) rig.pressFoot ((int) (c - '1')); else rig.selectScene ((int) (c - '1')); return true; } if (c == 'm' && feet) { rig.setFootMode ((FootMode) (((int) rig.footMode() + 1) % 3)); return true; }
    if (c == 't') { setPage (current == Page::tuner ? Page::rig : Page::tuner); return true; } if (c == 'b' && current != Page::stage) { setLibrary (! libraryOpen || current != Page::rig); return true; } return false;
}

void MainView::askSave()
{
    dialog = std::make_unique<AlertWindow> ("Guardar preset", u8 ("Se guarda en Documentos/GuitarraSC/Presets."), MessageBoxIconType::NoIcon, this); dialog->setLookAndFeel (&look); dialog->addTextEditor ("nombre", rig.name(), "Nombre"); dialog->addTextEditor ("grupo", rig.group(), "Grupo (opcional)");
    dialog->addButton ("Guardar", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancelar", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<MainView> (this)] (int ok) { if (safe == nullptr || safe->dialog == nullptr) return; const auto name = safe->dialog->getTextEditorContents ("nombre"), group = safe->dialog->getTextEditorContents ("grupo"); if (ok == 1 && safe->rig.saveAs (name, group)) safe->say ("Preset guardado: " + safe->rig.name()); MessageManager::callAsync ([safe] { if (safe) safe->dialog.reset(); }); }), false);
}
void MainView::sceneMenu (int i, Rectangle<int> area)
{
    PopupMenu m; m.addSectionHeader ("Escena " + Rig::sceneTag (i)); m.addItem (u8 ("Cambiar nombre…"), [this, i] { askSceneName (i); });
    if (i != rig.scene()) { m.addItem (u8 ("Copiar aquí la escena ") + Rig::sceneTag (rig.scene()), [this, i] { rig.copySceneTo (i); }); m.addItem ("Vaciar", rig.sceneUsed (i), false, [this, i] { rig.clearScene (i); }); }
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (area));
}
void MainView::askSceneName (int i)
{
    dialog = std::make_unique<AlertWindow> ("Escena " + Rig::sceneTag (i), "Por ejemplo: Intro, Verso, Coro, Puente.", MessageBoxIconType::NoIcon, this); dialog->setLookAndFeel (&look); dialog->addTextEditor ("nombre", rig.sceneName (i), "Nombre");
    dialog->addButton ("Aceptar", 1, KeyPress (KeyPress::returnKey)); dialog->addButton ("Cancelar", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<MainView> (this), i] (int ok) { if (safe == nullptr || safe->dialog == nullptr) return; if (ok == 1) safe->rig.setSceneName (i, safe->dialog->getTextEditorContents ("nombre")); MessageManager::callAsync ([safe] { if (safe) safe->dialog.reset(); }); }), false);
}
void MainView::toggleRecord()
{
    auto& e = rig.engine; if (e.isRecording()) { e.stopRecording(); record.setToggleState (false, dontSendNotification); record.setButtonText ({}); resized(); say (u8 ("Grabación guardada en Documentos/GuitarraSC/Grabaciones")); return; }
    const auto f = rig.libraryFolder().getChildFile ("Grabaciones").getChildFile (Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S") + " " + File::createLegalFileName (rig.name()) + ".wav"); recordTicks = 0; if (e.startRecording (f)) { record.setToggleState (true, dontSendNotification); record.setButtonText ("0:00"); resized(); } else say (u8 ("No se pudo crear el archivo de grabación"));
}
void MainView::useFile (FileKind kind, const File& f)
{
    const Slot* target = nullptr; if (auto* s = rig.find (selection.uid); s != nullptr && selection.kind == Selection::Kind::block && s->type->file == kind) target = s; if (target == nullptr) for (auto& s : rig.slots()) if (s.type->file == kind) { target = &s; break; }
    std::uint32_t uid = target != nullptr ? target->uid : 0; if (target != nullptr) rig.setFile (uid, f);
    else { int at = (int) rig.slots().size(); for (int i = (int) rig.slots().size(); --i >= 0;) { const auto g = rig.slots()[(size_t) i].type->group; if (g == Group::cab || g == Group::time) at = i; if (kind == FileKind::ir && g == Group::amp) { at = i + 1; break; } } if (kind == FileKind::reference) at = (int) rig.slots().size(); if (const int close = rig.section (at).second; close >= 0) at = close + 1; uid = rig.addBlock (kind == FileKind::nam ? "nam" : kind == FileKind::reference ? "igualar" : "cabina", at, f); }
    if (uid != 0) choose ({ Selection::Kind::block, uid });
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
