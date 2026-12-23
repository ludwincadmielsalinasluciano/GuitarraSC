#include "Overlays.h"

namespace gsc
{
using namespace juce;

Note nearestNote (float hz, float reference)
{
    if (hz < 20) return {}; static constexpr const char* names[] { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    const float midi = 69 + 12 * std::log2 (hz / reference); const int n = roundToInt (midi); return { names[((n % 12) + 12) % 12], n / 12 - 1, (midi - (float) n) * 100, true };
}
const Note& TunerFeed::read()
{
    const auto p = rig.engine.tuner.analyse();
    if (p.hz <= 0 || p.clarity < 0.8f) { if (++missing > 14) { note = {}; shownHz = 0; count = 0; } return note; }
    missing = 0; if (shownHz > 0 && std::abs (std::log2 (p.hz / shownHz)) > 0.04f) count = 0;       // nota nueva: olvida la anterior
    recent[(size_t) (count++ % 5)] = p.hz; auto sorted = recent; const int n = std::min (count, 5); std::sort (sorted.begin(), sorted.begin() + n); shownHz = sorted[(size_t) (n / 2)]; note = nearestNote (shownHz, reference); return note;
}

static Colour tuneColour (const Note& n, float cents) { return ! n.valid ? colours::faint : std::abs (cents) < 3 ? colours::good : colours::warn; }
static void drawNeedle (Graphics& g, Rectangle<float> r, const Note& n, float cents)
{
    for (int i = -50; i <= 50; i += 5) { g.setColour (i == 0 ? colours::ivory : Colours::white.withAlpha (0.26f)); g.fillRect (Rectangle<float> (i == 0 ? 2.5f : 1.5f, r.getHeight() * (i == 0 ? 0.9f : i % 25 == 0 ? 0.6f : 0.35f)).withCentre ({ r.getCentreX() + r.getWidth() * (float) i / 100, r.getCentreY() })); }
    if (n.valid) { const auto bar = Rectangle<float> (5, r.getHeight()).withCentre ({ r.getCentreX() + r.getWidth() * std::clamp (cents, -50.0f, 50.0f) / 100, r.getCentreY() }); bloom (g, bar.getCentre(), 34, 26, tuneColour (n, cents), 0.6f); halo (g, bar, 2.5f, tuneColour (n, cents), 9); g.setColour (tuneColour (n, cents).brighter (0.3f)); g.fillRoundedRectangle (bar, 2.5f); }
}

TunerPanel::TunerPanel (Rig& r, TunerFeed& f) : rig (r), feed (f)
{
    down.size = up.size = 18; down.onClick = [this] { feed.setReference (feed.reference - 1); repaint(); }; up.onClick = [this] { feed.setReference (feed.reference + 1); repaint(); }; close.onClick = [this] { if (onClose) onClose(); };
    mute.setToggleState (r.settings() == nullptr || r.settings()->getBoolValue ("afinar_en_silencio", true), dontSendNotification);
    mute.onClick = [this] { const bool v = ! mute.getToggleState(); mute.setToggleState (v, dontSendNotification); if (rig.settings() != nullptr) rig.settings()->setValue ("afinar_en_silencio", v); rig.engine.tunerMute = v; };
    for (auto* c : { &down, &up, &close, &mute }) addAndMakeVisible (c);
}
void TunerPanel::poll() { note = feed.read(); smooth = note.valid ? smooth + 0.35f * (note.cents - smooth) : 0; repaint(); }
void TunerPanel::resized() { auto r = getLocalBounds().reduced (32, 24); auto top = r.removeFromTop (34), bottom = r.removeFromBottom (34); close.setBounds (top.removeFromRight (90)); top.removeFromRight (8); mute.setBounds (top.removeFromRight (170)); down.setBounds (bottom.removeFromLeft (36)); bottom.removeFromLeft (112); up.setBounds (bottom.removeFromLeft (36)); }
void TunerPanel::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat().reduced (14, 10); const auto c = tuneColour (note, smooth); const bool tuned = note.valid && std::abs (smooth) < 3; glass (g, all, 20, note.valid ? c : Colours::white, tuned ? 0.9f : 0.5f);
    if (note.valid) shine (g, all, 20, { all.getCentreX(), all.getBottom() }, all.getWidth() * 0.75f, all.getHeight() * 1.05f, c, tuned ? 0.42f : 0.16f);      // afinada, toda la sala se pone verde
    g.setColour (colours::dim); g.setFont (caps (12)); g.drawText ("AFINADOR", getLocalBounds().reduced (34, 24).removeFromTop (34), Justification::centredLeft);
    // Arco de cien cents, cincuenta a cada lado.
    auto r = all.reduced (30, 0).withTrimmedTop (62).withTrimmedBottom (64); constexpr float span = 1.05f; const float radius = std::min (r.getWidth() * 0.5f / std::sin (span), r.getHeight() * 0.86f), thick = std::max (9.0f, radius * 0.035f); const Point<float> o (r.getCentreX(), r.getY() + radius + thick + 16); const auto at = [&] (float cents) { return span * std::clamp (cents, -50.0f, 50.0f) / 50; };
    { const auto mid = o.translated (0, -radius * 0.4f); bloom (g, mid, radius * 0.95f, radius * 0.75f, note.valid ? c : colours::accent, note.valid ? 0.24f : 0.12f); }
    const auto arc = [&] (float a, float b, Colour k) { Path p; p.addCentredArc (o.x, o.y, radius, radius, 0, a, b, true); g.setColour (k); g.strokePath (p, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded)); };
    arc (-span, span, Colours::white.withAlpha (0.08f)); arc (at (-3), at (3), colours::good.withAlpha (tuned ? 0.9f : 0.38f)); if (note.valid && ! tuned) arc (std::min (0.0f, at (smooth)), std::max (0.0f, at (smooth)), c.withAlpha (0.45f));
    for (int i = -50; i <= 50; i += 5) { const bool main = i % 25 == 0; const float a = at ((float) i); g.setColour (i == 0 ? colours::ivory : main ? colours::dim : Colours::white.withAlpha (0.26f)); g.drawLine ({ o.getPointOnCircumference (radius - thick - 6, a), o.getPointOnCircumference (radius - thick - (i == 0 ? 34.0f : main ? 24.0f : 15.0f), a) }, i == 0 ? 3.0f : 1.6f); if (main) { g.setColour (colours::faint.brighter (0.2f)); g.setFont (text (13)); g.drawText ((i > 0 ? "+" : i < 0 ? u8 ("−") : String()) + String (std::abs (i)), Rectangle<float> (40, 18).withCentre (o.getPointOnCircumference (radius + thick + 9, a)), Justification::centred); } }
    if (note.valid) { const float a = at (smooth); const auto tip = o.getPointOnCircumference (radius, a); bloom (g, tip, thick * 5.5f, thick * 5.5f, c, 0.75f); g.setColour (c); g.drawLine ({ tip, o.getPointOnCircumference (radius - thick - 40, a) }, 4.0f); g.fillEllipse (Rectangle<float> (thick * 2, thick * 2).withCentre (tip)); g.setColour (colours::stage); g.fillEllipse (Rectangle<float> (thick * 0.9f, thick * 0.9f).withCentre (tip)); }

    const float size = std::min (170.0f, radius * 0.5f); auto word = Rectangle<float> (r.getWidth(), size * 1.1f).withCentre ({ o.x, o.y - radius * 0.42f }); g.setColour (note.valid ? c : colours::dim); g.setFont (note.valid ? title (size) : text (24, true)); g.drawText (note.valid ? note.name : u8 ("Toca una cuerda"), word, Justification::centred);
    if (! note.valid) { word = {}; } else { const float w = GlyphArrangement::getStringWidth (title (size), note.name); g.setColour (colours::faint.brighter (0.2f)); g.setFont (text (size * 0.24f, true)); g.drawText (String (note.octave), Rectangle<float> (o.x + w * 0.5f + 6, word.getBottom() - size * 0.42f, 50, size * 0.3f), Justification::centredLeft);
        g.setColour (c); g.setFont (text (18, true)); g.drawText (tuned ? "Afinada" : smooth < 0 ? "Aprieta la cuerda" : "Afloja la cuerda", Rectangle<float> (r.getWidth(), 26).withCentre ({ o.x, word.getBottom() + 14 }), Justification::centred); }
    auto foot = getLocalBounds().reduced (34, 24).removeFromBottom (34); if (note.valid) { g.setColour (c); g.setFont (text (24, true)); g.drawText ((smooth > 0.05f ? "+" : smooth < -0.05f ? u8 ("−") : String()) + String (std::abs (smooth), 1) + " cents", foot, Justification::centred); g.setColour (colours::dim); g.setFont (text (17)); g.drawText (String (feed.hz(), 1) + " Hz", foot, Justification::centredRight); }
    g.setColour (colours::ivory); g.setFont (text (15, true)); g.drawText ("La = " + String (roundToInt (feed.reference)) + " Hz", Rectangle<int>::leftTopRightBottom (down.getRight(), down.getY(), up.getX(), up.getBottom()), Justification::centred);
}

// ------------------------------------------------------------------------------------------- En vivo
StageView::StageView (Rig& r, TunerFeed& f) : board (r, true), rig (r), feed (f), modes (r)
{
    previous.onClick = [this] { rig.step (-1); }; next.onClick = [this] { rig.step (1); }; key = sceneColour (rig.scene()); setOpaque (true); exit.onClick = [this] { if (onClose) onClose(); }; silent.lit = colours::warn; silent.setToggleState (true, dontSendNotification); silent.onClick = [this] { rig.engine.outputMute = false; silent.setVisible (false); };
    for (Component* b : std::initializer_list<Component*> { &previous, &next, &exit, &modes, &board, &in, &outL, &outR }) addAndMakeVisible (b); addChildComponent (silent); in.horizontal = outL.horizontal = outR.horizontal = true;
}
void StageView::refresh() { modes.refresh(); silent.setVisible (rig.engine.outputMute); resized(); board.repaint(); repaint(); }
void StageView::poll()
{
    auto& e = rig.engine; in.set (e.inputPeak); outL.set (e.outputPeakL); outR.set (e.outputPeakR); board.poll(); const auto old = note; note = feed.read(); if (silent.isVisible() != e.outputMute.load()) silent.setVisible (e.outputMute);
    if (const auto want = sceneColour (rig.scene()); key != want) { const auto next_ = calm() ? want : key.interpolatedWith (want, 0.45f); key = next_ == key || std::abs (next_.getHue() - want.getHue()) < 0.01f ? want : next_; repaint(); }
    std::vector<float> now; for (auto& s : rig.slots()) now.push_back (s.block->on ? 1.0f : 0.0f);
    if (now != seen) { seen = std::move (now); repaint(); } else if (old.valid != note.valid || (note.valid && (old.name != note.name || std::abs (old.cents - note.cents) > 0.5f))) repaint (needle.expanded (70, 12));
}
// Lo que viene al avanzar: la siguiente escena en uso o, si no hay más, el preset siguiente.
String StageView::following() const
{
    if (rig.footMode() != FootMode::presets) for (int i = rig.scene() + 1; i < kScenes; ++i) if (rig.sceneUsed (i)) return Rig::sceneTag (i) + " " + (rig.sceneName (i).isNotEmpty() ? rig.sceneName (i) : "Escena " + Rig::sceneTag (i));
    const auto& list = rig.presets(); if (list.empty()) return {}; const int k = (rig.currentIndex() + 1) % (int) list.size(); return presetCode (k) + " " + list[(size_t) k].name;
}
void StageView::resized()
{
    auto r = getLocalBounds().reduced (22, 16); auto top = r.removeFromTop (36); exit.setBounds (top.removeFromRight (92)); top.removeFromRight (10); modes.setBounds (top.removeFromRight (270)); top.removeFromRight (10); next.setBounds (top.removeFromRight (36)); top.removeFromRight (5); previous.setBounds (top.removeFromRight (36)); top.removeFromRight (14);
    small = top.removeFromLeft (top.getWidth() * 52 / 100); needle = top.withTrimmedLeft (66).withSizeKeepingCentre (std::max (10, std::min (260, top.getWidth() - 80)), 24); r.removeFromTop (4);
    large = r.removeFromTop (std::clamp (r.getHeight() * 14 / 100, 60, 104)); silent.setBounds (large.withTrimmedLeft (large.getWidth() - 190).withSizeKeepingCentre (190, 34).translated (0, 0)); r.removeFromTop (6);
    auto level = r.removeFromBottom (11); auto strip = r.removeFromBottom (54).toFloat().withTrimmedTop (14).withTrimmedBottom (8); in.setBounds (level.removeFromLeft (level.getWidth() / 2 - 8)); level.removeFromLeft (16); outL.setBounds (level.removeFromTop (5)); outR.setBounds (level.removeFromBottom (5)); board.setBounds (r.expanded (2));
    chips.clear(); std::vector<std::uint32_t> shown; for (auto& s : rig.slots()) if (s.type->role != Role::split) shown.push_back (s.uid); const float w = std::min (120.0f, strip.getWidth() / std::max (1.0f, (float) shown.size()));
    for (size_t i = 0; i < shown.size(); ++i) chips.push_back ({ shown[i], Rectangle<float> (strip.getX() + w * (float) i, strip.getY(), w, strip.getHeight()).withTrimmedRight (7) });
}
void StageView::paint (Graphics& g)
{
    backdrop.paint (g, getLocalBounds(), key, modeColour (rig.footMode()), 1.25f); const auto scene = rig.sceneName (rig.scene()); const bool named = scene.isNotEmpty() && rig.footMode() != FootMode::presets; const auto code = presetCode (rig.currentIndex()), preset = rig.name() + (rig.isModified() ? " *" : "");
    // Arriba, en pequeño, el preset; en grande, la escena si tiene nombre.
    auto s = small; const auto tag = s.removeFromLeft (74).toFloat().withSizeKeepingCentre (74, 22); halo (g, tag, 11, colours::good.withAlpha (0.7f), 9); g.setColour (colours::good); g.fillRoundedRectangle (tag, 11); g.setColour (colours::deck); g.setFont (caps (11.5f)); g.drawText ("EN VIVO", tag, Justification::centred); s.removeFromLeft (14);
    g.setColour (colours::dim); g.setFont (text (16)); g.drawText ((named ? code + "   " + preset : "Escena " + Rig::sceneTag (rig.scene()) + (scene.isNotEmpty() ? u8 (" · ") + scene : String())), s, Justification::centredLeft, true);
    auto big = large.toFloat(); const float size = std::min (64.0f, big.getHeight() * 0.8f); const auto next_ = "Sigue  " + following(); const auto after = big.removeFromRight (std::min (big.getWidth() * 0.34f, GlyphArrangement::getStringWidth (text (17), next_) + 12)); if (! silent.isVisible()) { g.setColour (colours::faint.brighter (0.25f)); g.setFont (text (17)); fitText (g, next_, after, Justification::centredRight); }
    const auto lead = named ? Rig::sceneTag (rig.scene()) : code; g.setFont (title (size * 0.86f)); g.setColour (key.interpolatedWith (Colours::white, 0.2f)); const float lw = GlyphArrangement::getStringWidth (title (size * 0.86f), lead) + size * 0.32f; g.drawText (lead, big.removeFromLeft (lw), Justification::centredLeft);
    g.setColour (Colours::white); g.setFont (title (size)); fitText (g, named ? scene : preset, big, Justification::centredLeft);
    if (note.valid) { g.setColour (tuneColour (note, note.cents)); g.setFont (text (22, true)); g.drawText (note.name, needle.withX (needle.getX() - 58).withWidth (50).expanded (0, 6), Justification::centredRight); drawNeedle (g, needle.toFloat(), note, note.cents); }
    for (auto& [uid, r] : chips) if (auto* x = rig.find (uid))
    {
        const bool on = x->block->on; const auto c = glow (*x->type); glass (g, r, r.getHeight() * 0.5f, on ? c : Colours::white, on ? 1.5f : 0.35f); auto t = r.reduced (11, 0); const auto dot = t.removeFromLeft (7).withSizeKeepingCentre (7, 7); if (on) bloom (g, dot.getCentre(), 13, 13, c, 0.8f); g.setColour (on ? c.interpolatedWith (Colours::white, 0.3f) : colours::faint.withAlpha (0.6f)); g.fillEllipse (dot); t.removeFromLeft (7);
        g.setColour (on ? colours::ivory : colours::faint.brighter (0.15f)); g.setFont (text (13, true)); fitText (g, x->type->role == Role::join ? String ("Camino B") : u8 (x->type->shortName), t, Justification::centredLeft);
    }
}
void StageView::mouseDown (const MouseEvent& e) { for (auto& [uid, r] : chips) if (r.contains (e.position)) if (auto* s = rig.find (uid)) { rig.setOn (uid, ! s->block->on); repaint(); return; } }

// ------------------------------------------------------------------------------------------- Audio
// Orden en pantalla: los ocho pulsadores en dos columnas y después el resto.
static constexpr std::array<GlobalAction, (size_t) GlobalAction::count> shownActions { GlobalAction::foot1, GlobalAction::foot5, GlobalAction::foot2, GlobalAction::foot6, GlobalAction::foot3, GlobalAction::foot7, GlobalAction::foot4, GlobalAction::foot8,
    GlobalAction::previous, GlobalAction::next, GlobalAction::footMode, GlobalAction::tuner, GlobalAction::tap };
AudioPanel::AudioPanel (Rig& r, AudioDeviceManager& d) : rig (r), devices (d), selector (d, 1, 2, 1, 2, true, false, false, false)
{
    selector.setSize (560, 460); view.setViewedComponent (&selector, false); view.setScrollBarsShown (true, false); addAndMakeVisible (view); close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (close);
    const auto show = [this] { motion.setToggleState (! calm(), dontSendNotification); motion.setButtonText (calm() ? "No" : u8 ("Sí")); }; show(); motion.setTitle ("Luces en movimiento"); motion.size = 13.5f; addAndMakeVisible (motion);
    motion.onClick = [this, show] { setMotion (calm()); if (rig.settings() != nullptr) rig.settings()->setValue ("luces_en_movimiento", ! calm()); show(); };
    for (int k = 0; k < (int) GlobalAction::count; ++k)
    {
        const int i = (int) shownActions[(size_t) k]; auto* b = actions.add (new BarButton (u8 (Rig::actionName ((GlobalAction) i)))); b->size = 13; b->setTooltip ("Pulsa y pisa el pedal que quieras usar. Pulsa otra vez para dejarla sin pedal");
        b->onClick = [this, i] { if (learning == i) { rig.cancelLearn(); rig.forget ((GlobalAction) i); learning = -1; } else { rig.learn ((GlobalAction) i); learning = i; } poll(); }; addAndMakeVisible (b);
    }
    poll();
}
void AudioPanel::poll()
{
    if (learning >= 0 && ! rig.isLearning()) learning = -1;
    for (int k = 0; k < actions.size(); ++k) { const int i = (int) shownActions[(size_t) k], cc = rig.actionCc ((GlobalAction) i); actions[k]->setButtonText (learning == i ? String ("Pisa el pedal...") : u8 (Rig::actionName ((GlobalAction) i)) + (cc >= 0 ? "   " + Rig::midiName (cc) : String())); actions[k]->setToggleState (learning == i, dontSendNotification); }
    String s; if (auto* d = devices.getCurrentAudioDevice()) { const double rate = d->getCurrentSampleRate(); const int total = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples(); s = String (rate / 1000, 1) + " kHz, bloque de " + String (d->getCurrentBufferSizeSamples()) + " muestras. Latencia que declara el controlador: " + String (1000.0 * total / std::max (1.0, rate), 1) + " ms"; if (d->getActiveInputChannels().isZero()) s = u8 ("No hay ninguna entrada elegida: la guitarra no llegará a la aplicación."); } else s = u8 ("No hay ninguna interfaz de audio abierta.");
    if (s != status) { status = s; repaint(); }
}
void AudioPanel::resized()
{
    box = getLocalBounds().withSizeKeepingCentre (std::min (1060, getWidth() - 32), std::min (640, getHeight() - 24)); auto r = box.reduced (26, 0); auto head = r.removeFromTop (58); close.setBounds (head.removeFromRight (90).withSizeKeepingCentre (90, 34)); r.removeFromTop (44); r.removeFromBottom (18);
    auto left = r.removeFromLeft (r.getWidth() * 60 / 100); screen = left.removeFromBottom (58); motion.setBounds (screen.withTrimmedLeft (screen.getWidth() - 84).withSizeKeepingCentre (84, 32).translated (-8, 0)); left.removeFromBottom (8); view.setBounds (left); selector.setSize (left.getWidth() - 12, std::max (selector.getHeight(), 420)); r.removeFromLeft (28); midi = r; r.removeFromTop (102); for (int k = 0; k < actions.size(); ++k) { const int w = (r.getWidth() - 6) / 2; actions[k]->setBounds (r.getX() + (k % 2) * (w + 6), r.getY() + (k / 2) * 40 + (k >= 8 ? 12 : 0), w, 34); }
}
void AudioPanel::paint (Graphics& g)
{
    const auto pane = box.toFloat(); g.setColour (colours::deck.withAlpha (0.45f)); g.fillRoundedRectangle (pane, 20); glass (g, pane, 20, Colours::white, 0.7f); auto r = box.reduced (26, 0); g.setColour (Colours::white.withAlpha (0.08f)); g.fillRect (box.getX() + 1, box.getY() + 57, box.getWidth() - 2, 1);
    g.setColour (colours::ivory); g.setFont (text (18, true)); g.drawText ("Audio y MIDI", r.removeFromTop (58), Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (14)); g.drawFittedText (status, r.removeFromTop (40), Justification::centredLeft, 1);
    { auto s = screen.withTrimmedRight (110); g.setColour (Colours::white.withAlpha (0.08f)); g.fillRect (screen.withHeight (1).withTrimmedRight (14)); s.removeFromTop (8); g.setColour (colours::ivory); g.setFont (text (14.5f, true)); g.drawText ("Luces en movimiento", s.removeFromTop (22), Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (13)); g.drawFittedText (u8 ("El pulso del tempo y la señal que recorre el cable."), s.removeFromTop (20), Justification::centredLeft, 1, 0.8f); }
    auto right = midi; g.setColour (Colours::white.withAlpha (0.08f)); g.fillRect (midi.getX() - 14, midi.getY(), 1, midi.getHeight()); g.setColour (colours::dim); g.setFont (caps (11.5f)); g.drawText ("PEDALERA MIDI", right.removeFromTop (22), Justification::centredLeft); g.setFont (text (13)); g.drawFittedText (u8 ("Pulsa una acción y pisa el pedal: vale un CC, una nota o un cambio de programa (PC). Los pulsadores mueven pedales, escenas o presets según el modo de la pedalera. Un PC sin asignar elige el preset con ese número."), right.removeFromTop (74), Justification::topLeft, 5, 0.85f);
}
} // namespace gsc
