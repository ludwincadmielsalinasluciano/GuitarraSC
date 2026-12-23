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

static void drawNeedle (Graphics& g, Rectangle<float> r, const Note& n, float cents)
{
    const bool tuned = n.valid && std::abs (cents) < 3; const auto c = ! n.valid ? colours::faint : tuned ? colours::good : colours::lamp;
    for (int i = -50; i <= 50; i += 2) { const float x = r.getCentreX() + r.getWidth() * (float) i / 100, h = i % 10 == 0 ? r.getHeight() * 0.55f : r.getHeight() * 0.28f; g.setColour (i == 0 ? colours::ivory : colours::line.brighter (0.2f)); g.fillRect (Rectangle<float> (i == 0 ? 3.0f : 1.5f, i == 0 ? r.getHeight() * 0.8f : h).withCentre ({ x, r.getCentreY() })); }
    if (n.valid) { const float x = r.getCentreX() + r.getWidth() * std::clamp (cents, -50.0f, 50.0f) / 100; g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (Rectangle<float> (18, r.getHeight()).withCentre ({ x, r.getCentreY() }), 5); g.setColour (c); g.fillRoundedRectangle (Rectangle<float> (6, r.getHeight()).withCentre ({ x, r.getCentreY() }), 3); }
}

TunerPanel::TunerPanel (Rig& r, TunerFeed& f) : rig (r), feed (f), mute ("Silenciar al afinar", { [&r] { return r.settings() == nullptr || r.settings()->getBoolValue ("afinar_en_silencio", true) ? 1.0f : 0.0f; }, [&r] (float v) { if (r.settings() != nullptr) r.settings()->setValue ("afinar_en_silencio", v > 0.5f); r.engine.tunerMute = v > 0.5f; }, {}, {}, {} }, colours::ivory)
{
    down.onClick = [this] { feed.setReference (feed.reference - 1); repaint(); }; up.onClick = [this] { feed.setReference (feed.reference + 1); repaint(); }; close.onClick = [this] { if (onClose) onClose(); };
    down.setTitle ("Bajar la referencia"); up.setTitle ("Subir la referencia"); for (Component* c : { (Component*) &down, (Component*) &up, (Component*) &close, (Component*) &mute }) addAndMakeVisible (c);
}
void TunerPanel::poll() { note = feed.read(); smooth = note.valid ? smooth + 0.35f * (note.cents - smooth) : 0; repaint(); }
void TunerPanel::resized() { auto r = getLocalBounds().reduced (18, 10).removeFromTop (32); close.setBounds (r.removeFromRight (90)); auto b = getLocalBounds().reduced (18, 12).removeFromBottom (32); mute.setBounds (b.removeFromLeft (220)); up.setBounds (b.removeFromRight (36)); b.removeFromRight (110); down.setBounds (b.removeFromRight (36)); }
void TunerPanel::paint (Graphics& g)
{
    g.fillAll (colours::stage); auto r = getLocalBounds().toFloat().reduced (18, 10); g.setColour (colours::ivory); g.setFont (label (25, true)); g.drawText ("Afinador", r.removeFromTop (32), Justification::centredLeft); r.removeFromBottom (40);
    auto needle = r.removeFromBottom (std::min (70.0f, r.getHeight() * 0.28f)).withSizeKeepingCentre (std::min (r.getWidth() * 0.8f, 640.0f), std::min (56.0f, r.getHeight() * 0.25f)); drawNeedle (g, needle, note, smooth);
    const bool tuned = note.valid && std::abs (smooth) < 3; const float size = std::min (150.0f, r.getHeight() * 0.72f); g.setColour (! note.valid ? colours::faint : tuned ? colours::good : colours::ivory); g.setFont (label (note.valid ? size : 24, note.valid)); g.drawText (note.valid ? note.name : u8 ("Toca una cuerda"), r.withTrimmedBottom (26), Justification::centred);
    if (note.valid) { g.setColour (colours::dim); g.setFont (label (16)); g.drawText (String (feed.hz(), 1) + " Hz   " + (tuned ? String ("afinada") : (smooth > 0 ? "+" : u8 ("−")) + String (std::abs (smooth), 0) + " cents"), r.removeFromBottom (24), Justification::centred); }
    g.setColour (colours::ivory); g.setFont (label (15)); g.drawText ("La = " + String (roundToInt (feed.reference)) + " Hz", Rectangle<int>::leftTopRightBottom (down.getRight(), down.getY(), up.getX(), up.getBottom()), Justification::centred);
}

// ------------------------------------------------------------------------------------------- Escenas
SceneButton::SceneButton (Rig& r, int i) : Button ("Escena " + Rig::sceneLetter (i)), rig (r), index (i) { refresh(); }
void SceneButton::refresh()
{
    const auto name = rig.sceneName (index); setTitle ("Escena " + Rig::sceneLetter (index) + (name.isNotEmpty() ? ", " + name : String())); setToggleState (index == rig.scene(), dontSendNotification);
    setTooltip (u8 ("Recuerda qué bloques suenan y sus valores. Tecla ") + String (index + 1) + ". Clic derecho: nombre, copiar o vaciar"); repaint();
}
void SceneButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool on = getToggleState(), used = rig.sceneUsed (index); const auto name = rig.sceneName (index);
    auto c = on ? colours::lamp : used ? colours::raised : colours::panel; if (down) c = c.darker (0.2f); else if (over) c = c.brighter (0.12f); g.setColour (c); g.fillRoundedRectangle (r, 5);
    if (! on && ! used) { g.setColour (colours::line); g.drawRoundedRectangle (r, 5, 1); } if (hasKeyboardFocus (true)) { g.setColour (on ? colours::ivory : colours::lamp); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1.4f); }
    g.setColour (on ? colours::deck : used ? colours::ivory : colours::faint); auto t = getLocalBounds().reduced (8, 0);
    if (name.isEmpty()) { g.setFont (label (16, true)); g.drawText (Rig::sceneLetter (index), t, Justification::centred); return; }
    g.setFont (label (13, true)); g.setOpacity (0.75f); g.drawText (Rig::sceneLetter (index), t.removeFromLeft (14), Justification::centredLeft); g.setOpacity (1.0f); g.setFont (label (15, true)); g.drawFittedText (name, t, Justification::centred, 1, 0.7f);
}

// ------------------------------------------------------------------------------------------- Escenario
StageView::StageView (Rig& r, TunerFeed& f) : rig (r), feed (f)
{
    previous.size = next.size = 44; previous.setTitle ("Preset anterior"); next.setTitle ("Preset siguiente"); previous.onClick = [this] { rig.step (-1); }; next.onClick = [this] { rig.step (1); }; exit.onClick = [this] { if (onClose) onClose(); }; tap.onClick = [this] { rig.tap(); }; tap.size = 18;
    for (auto* b : { &previous, &next, &exit, &tap }) addAndMakeVisible (b); for (auto* m : { &in, &outL, &outR }) addAndMakeVisible (m);
    static constexpr const char* names[] { "Pedales", "Escenas", "Presets" }; static constexpr const char* help[] { "Cada pulsador enciende o apaga un bloque", "Cada pulsador elige una escena", "Cada pulsador elige un preset del banco" };
    for (int i = 0; i < 3; ++i) { auto& b = modes[(size_t) i]; b = std::make_unique<BarButton> (names[i], u8 (help[i]) + ". Tecla M para cambiar"); b->size = 16; b->onClick = [this, i] { rig.setFootMode ((FootMode) i); }; addAndMakeVisible (*b); }
}
void StageView::refresh() { tap.setButtonText (String (roundToInt (rig.bpm())) + " BPM"); for (int i = 0; i < 3; ++i) modes[(size_t) i]->setToggleState ((int) rig.footMode() == i, dontSendNotification); resized(); repaint(); }
void StageView::poll()
{
    auto& e = rig.engine; in.set (e.inputPeak); outL.set (e.outputPeakL); outR.set (e.outputPeakR); const auto old = note; note = feed.read();
    std::vector<float> now; for (auto& s : rig.slots()) { now.push_back (s.block->on ? 1.0f : 0.0f); now.push_back (s.block->engaged() ? 1.0f : 0.0f); }
    if (now != seen || old.valid != note.valid || (note.valid && (old.name != note.name || std::abs (old.cents - note.cents) > 0.5f))) { seen = std::move (now); repaint(); }
}
void StageView::resized()
{
    auto r = getLocalBounds().reduced (24, 18); auto top = r.removeFromTop (36); exit.setBounds (top.removeFromRight (170)); tap.setBounds (top.removeFromLeft (110));
    auto centre = top.withSizeKeepingCentre (std::min (330, top.getWidth()), 36); for (auto& b : modes) { b->setBounds (centre.removeFromLeft (106)); centre.removeFromLeft (6); }
    const int h = r.getHeight(); auto name = r.removeFromTop (h * 27 / 100); previous.setBounds (name.removeFromLeft (110).reduced (0, 14)); next.setBounds (name.removeFromRight (110).reduced (0, 14));
    auto bottom = r.removeFromBottom (h * 15 / 100); auto level = r.removeFromBottom (12).toFloat(); in.horizontal = outL.horizontal = outR.horizontal = true;
    in.setBounds (level.withTrimmedRight (level.getWidth() / 2 + 8).toNearestInt()); auto out = level.withTrimmedLeft (level.getWidth() / 2 + 8).toNearestInt(); outL.setBounds (out.removeFromTop (5)); outR.setBounds (out.removeFromBottom (5));
    const auto field = r.toFloat().withTrimmedBottom (10); for (int i = 0; i < kFeet; ++i) { const float w = field.getWidth() / 4, ph = field.getHeight() / 2; pads[(size_t) i] = Rectangle<float> (field.getX() + w * (float) (i % 4), field.getY() + ph * (float) (i / 4), w, ph).reduced (6, 5); }
    stomps.clear(); const auto b = bottom.toFloat().withTrimmedTop (10); std::vector<std::uint32_t> shown; for (auto& s : rig.slots()) if (s.type->role != Role::split) shown.push_back (s.uid); const int n = (int) shown.size();
    for (int i = 0; i < n; ++i) { const float w = std::min (130.0f, b.getWidth() / (float) n), x = b.getCentreX() - w * (float) n / 2; stomps.push_back ({ shown[(size_t) i], Rectangle<float> (x + w * (float) i, b.getY(), w, b.getHeight()).reduced (3, 0) }); }
}
void StageView::paintPad (Graphics& g, int i)
{
    const auto p = pads[(size_t) i]; String big, small; bool on = false, used = true; auto lit = colours::lamp;
    if (rig.footMode() == FootMode::scenes) { on = i == rig.scene(); used = rig.sceneUsed (i); big = rig.sceneName (i); small = Rig::sceneLetter (i); if (big.isEmpty()) std::swap (big, small); }
    else if (rig.footMode() == FootMode::presets) { const int k = rig.presetOnFoot (i); used = k >= 0; on = used && k == rig.currentIndex(); if (used) { big = rig.presets()[(size_t) k].name; small = rig.presets()[(size_t) k].group; } }
    else if (const auto* s = rig.onFoot (i)) { on = s->block->engaged(); big = u8 (s->type->name); lit = s->type->role == Role::join ? colours::lamp : enamel (*s->type).withMultipliedBrightness (1.15f); if (s->type->role == Role::join) big = "Camino B"; } else used = false;
    g.setColour (on ? lit : used ? colours::raised : colours::panel); g.fillRoundedRectangle (p, 10); if (! on) { g.setColour (used ? colours::line.brighter (0.2f) : colours::line); g.drawRoundedRectangle (p.reduced (0.5f), 10, 1.2f); }
    const auto ink = on ? (lit.getPerceivedBrightness() > 0.55f ? colours::deck : colours::ivory) : used ? colours::ivory : colours::faint; auto in = p.reduced (14, 10);
    g.setColour (ink.withMultipliedAlpha (0.6f)); g.setFont (label (17, true)); g.drawText (String (i + 1), in, Justification::topLeft); if (small.isNotEmpty()) g.drawText (small, in, Justification::topRight, true);
    if (rig.footMode() == FootMode::pedals && used) DeviceArt::lampLight (g, { p.getCentreX(), p.getY() + 20 }, 6, on);
    g.setColour (ink); g.setFont (label (std::min (big.length() == 1 ? 64.0f : 34.0f, p.getHeight() * 0.5f), true)); fitText (g, big, in.withTrimmedTop (18), Justification::centred, 2);
}
void StageView::paint (Graphics& g)
{
    g.fillAll (colours::deck); const auto name = Rectangle<int>::leftTopRightBottom (previous.getRight() + 16, previous.getY(), next.getX() - 16, previous.getBottom()).toFloat();
    g.setColour (colours::ivory); g.setFont (label (std::min (80.0f, name.getHeight() * 0.62f), true)); fitText (g, rig.name(), name.withTrimmedBottom (name.getHeight() * 0.24f), Justification::centred, 1);
    const auto& list = rig.presets(); const int at = rig.currentIndex(); g.setColour (colours::dim); g.setFont (text (18));
    const auto scene = "Escena " + Rig::sceneLetter (rig.scene()) + (rig.sceneName (rig.scene()).isNotEmpty() ? u8 (" · ") + rig.sceneName (rig.scene()) : String()), after = list.empty() ? String() : u8 ("      Sigue: ") + list[(size_t) ((at + 1) % (int) list.size())].name;
    g.drawText (scene + after, name.withTop (name.getBottom() - name.getHeight() * 0.24f), Justification::centredTop);
    if (note.valid) { const bool tuned = std::abs (note.cents) < 3; auto t = Rectangle<int>::leftTopRightBottom (tap.getRight() + 16, tap.getY(), modes[0]->getX() - 16, tap.getBottom()).toFloat(); g.setColour (tuned ? colours::good : colours::ivory); g.setFont (label (26, true)); g.drawText (note.name, t.removeFromLeft (52), Justification::centredLeft); drawNeedle (g, t.reduced (4, 6), note, note.cents); }
    for (int i = 0; i < kFeet; ++i) paintPad (g, i);
    for (auto& [uid, r] : stomps) if (auto* s = rig.find (uid))
    {
        const bool on = s->block->on; const auto c = enamel (*s->type); g.setColour (on ? c.withMultipliedBrightness (1.15f) : colours::panel); g.fillRoundedRectangle (r, 7); g.setColour (on ? Colours::white.withAlpha (0.25f) : colours::line); g.drawRoundedRectangle (r.reduced (0.5f), 7, 1.2f);
        g.setColour (on ? (c.getPerceivedBrightness() > 0.55f ? Colour (0xff1c1a17) : colours::ivory) : colours::faint); g.setFont (label (std::min (17.0f, r.getWidth() * 0.22f), true)); fitText (g, u8 (s->type->shortName), r.withTrimmedTop (r.getHeight() * 0.40f).reduced (4, 0), Justification::centred);
        DeviceArt::lampLight (g, { r.getCentreX(), r.getY() + r.getHeight() * 0.26f }, 4, on);
    }
}
void StageView::mouseDown (const MouseEvent& e)
{ for (int i = 0; i < kFeet; ++i) if (pads[(size_t) i].contains (e.position)) { rig.pressFoot (i); repaint(); return; } for (auto& [uid, r] : stomps) if (r.contains (e.position)) if (auto* s = rig.find (uid)) { rig.setOn (uid, ! s->block->on); repaint(); return; } }

// ------------------------------------------------------------------------------------------- Audio
// Orden en pantalla: los ocho pulsadores en dos columnas y después el resto.
static constexpr std::array<GlobalAction, (size_t) GlobalAction::count> shownActions { GlobalAction::foot1, GlobalAction::foot5, GlobalAction::foot2, GlobalAction::foot6, GlobalAction::foot3, GlobalAction::foot7, GlobalAction::foot4, GlobalAction::foot8,
    GlobalAction::previous, GlobalAction::next, GlobalAction::footMode, GlobalAction::tuner, GlobalAction::tap };
AudioPanel::AudioPanel (Rig& r, AudioDeviceManager& d) : rig (r), devices (d), selector (d, 1, 2, 1, 2, true, false, false, false)
{
    selector.setSize (560, 460); view.setViewedComponent (&selector, false); view.setScrollBarsShown (true, false); addAndMakeVisible (view); close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (close);
    for (int k = 0; k < (int) GlobalAction::count; ++k)
    {
        const int i = (int) shownActions[(size_t) k]; auto* b = actions.add (new BarButton (u8 (Rig::actionName ((GlobalAction) i)))); b->size = 13.5f; b->setTooltip ("Pulsa y pisa el pedal que quieras usar. Pulsa otra vez para dejarla sin pedal");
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
    auto r = getLocalBounds().withSizeKeepingCentre (std::min (1000, getWidth() - 40), std::min (620, getHeight() - 30)); auto head = r.removeFromTop (44); close.setBounds (head.removeFromRight (100).withSizeKeepingCentre (100, 34)); r.removeFromTop (34);
    auto left = r.removeFromLeft (r.getWidth() * 62 / 100); view.setBounds (left); selector.setSize (left.getWidth() - 12, std::max (selector.getHeight(), 420)); r.removeFromLeft (24); r.removeFromTop (92); for (int k = 0; k < actions.size(); ++k) { const int w = (r.getWidth() - 6) / 2; actions[k]->setBounds (r.getX() + (k % 2) * (w + 6), r.getY() + (k / 2) * 40 + (k >= 8 ? 12 : 0), w, 34); }
}
void AudioPanel::paint (Graphics& g)
{
    g.fillAll (colours::stage); auto r = getLocalBounds().withSizeKeepingCentre (std::min (1000, getWidth() - 40), std::min (620, getHeight() - 30)); g.setColour (colours::ivory); g.setFont (label (25, true)); g.drawText ("Audio y MIDI", r.removeFromTop (44), Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (14)); g.drawFittedText (status, r.removeFromTop (24), Justification::centredLeft, 1);
    r.removeFromTop (10); auto right = r.withTrimmedLeft (r.getWidth() * 62 / 100 + 24); g.setColour (colours::ivory); g.setFont (label (17, true)); g.drawText ("Pedalera MIDI", right.removeFromTop (24), Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (13.5f)); g.drawFittedText (u8 ("Pulsa una acción y pisa el pedal: vale un CC, una nota o un cambio de programa (PC). En el Escenario eliges si los pulsadores mueven pedales, escenas o presets. Un PC sin asignar elige el preset con ese número."), right.removeFromTop (68), Justification::topLeft, 4, 0.85f);
}
} // namespace gsc
