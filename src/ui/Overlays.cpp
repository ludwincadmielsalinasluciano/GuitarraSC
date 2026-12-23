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

// ------------------------------------------------------------------------------------------- Escenario
StageView::StageView (Rig& r, TunerFeed& f) : rig (r), feed (f)
{
    previous.size = next.size = 44; previous.setTitle ("Preset anterior"); next.setTitle ("Preset siguiente"); previous.onClick = [this] { rig.step (-1); }; next.onClick = [this] { rig.step (1); }; exit.onClick = [this] { if (onClose) onClose(); }; tap.onClick = [this] { rig.tap(); }; tap.size = 18;
    for (auto* b : { &previous, &next, &exit, &tap }) addAndMakeVisible (b); for (auto* m : { &in, &outL, &outR }) addAndMakeVisible (m);
}
void StageView::refresh() { tap.setButtonText (String (roundToInt (rig.bpm())) + " BPM"); resized(); repaint(); }
void StageView::poll()
{
    auto& e = rig.engine; in.set (e.inputPeak); outL.set (e.outputPeakL); outR.set (e.outputPeakR); const auto old = note; note = feed.read();
    std::vector<float> now; for (auto& s : rig.slots()) now.push_back (s.block->on ? 1.0f : 0.0f); if (now != seen || old.valid != note.valid || (note.valid && (old.name != note.name || std::abs (old.cents - note.cents) > 0.5f))) { seen = std::move (now); repaint(); }
}
void StageView::resized()
{
    auto r = getLocalBounds().reduced (24, 18); auto top = r.removeFromTop (34); exit.setBounds (top.removeFromRight (180)); tap.setBounds (top.removeFromLeft (120));
    auto meters = getLocalBounds().removeFromRight (24).reduced (6, 70); juce::ignoreUnused (meters); const int h = r.getHeight();
    auto name = r.removeFromTop (h * 34 / 100); previous.setBounds (name.removeFromLeft (110).reduced (0, 14)); next.setBounds (name.removeFromRight (110).reduced (0, 14));
    auto bottom = r.removeFromBottom (h * 27 / 100); auto level = r.removeFromBottom (12).toFloat(); in.horizontal = outL.horizontal = outR.horizontal = true;
    in.setBounds (level.withTrimmedRight (level.getWidth() / 2 + 8).toNearestInt()); auto out = level.withTrimmedLeft (level.getWidth() / 2 + 8).toNearestInt(); outL.setBounds (out.removeFromTop (5)); outR.setBounds (out.removeFromBottom (5));
    auto scenes = r.toFloat().reduced (0, 12); for (int i = 0; i < kScenes; ++i) { const float w = scenes.getWidth() / kScenes; pads[(size_t) i] = Rectangle<float> (scenes.getX() + w * (float) i, scenes.getY(), w, scenes.getHeight()).reduced (6, 0); }
    stomps.clear(); const auto b = bottom.toFloat().withTrimmedTop (10); const int n = (int) rig.slots().size(); for (int i = 0; i < n; ++i) { const float w = std::min (150.0f, b.getWidth() / (float) n), x = b.getCentreX() - w * (float) n / 2; stomps.push_back ({ rig.slots()[(size_t) i].uid, Rectangle<float> (x + w * (float) i, b.getY(), w, b.getHeight()).reduced (4, 0) }); }
}
void StageView::paint (Graphics& g)
{
    g.fillAll (colours::deck); const auto name = Rectangle<int>::leftTopRightBottom (previous.getRight() + 16, previous.getY(), next.getX() - 16, previous.getBottom()).toFloat();
    g.setColour (colours::ivory); g.setFont (label (std::min (84.0f, name.getHeight() * 0.62f), true)); fitText (g, rig.name(), name.withTrimmedBottom (name.getHeight() * 0.24f), Justification::centred, 1);
    const auto& list = rig.presets(); const int at = rig.currentIndex(); g.setColour (colours::dim); g.setFont (text (18));
    g.drawText (list.empty() ? String() : "Sigue: " + list[(size_t) ((at + 1) % (int) list.size())].name, name.withTop (name.getBottom() - name.getHeight() * 0.24f), Justification::centredTop);
    if (note.valid) { const bool tuned = std::abs (note.cents) < 3; auto t = Rectangle<float> ((float) tap.getRight() + 24, (float) tap.getY(), 300, (float) tap.getHeight()); g.setColour (tuned ? colours::good : colours::ivory); g.setFont (label (26, true)); g.drawText (note.name, t.removeFromLeft (62), Justification::centredLeft); drawNeedle (g, t.reduced (6, 5), note, note.cents); }
    for (int i = 0; i < kScenes; ++i)
    {
        const auto p = pads[(size_t) i]; const bool on = i == rig.scene(), used = rig.sceneUsed (i); g.setColour (on ? colours::lamp : used ? colours::raised : colours::panel); g.fillRoundedRectangle (p, 10); if (! on) { g.setColour (used ? colours::line.brighter (0.2f) : colours::line); g.drawRoundedRectangle (p.reduced (0.5f), 10, 1.2f); }
        g.setColour (on ? colours::deck : used ? colours::ivory : colours::faint); g.setFont (label (std::min (72.0f, p.getHeight() * 0.6f), true)); g.drawText (String::charToString ((juce_wchar) ('A' + i)), p, Justification::centred);
    }
    for (auto& [uid, r] : stomps) if (auto* s = rig.find (uid))
    {
        const bool on = s->block->on; const auto c = enamel (*s->type); g.setColour (on ? c.withMultipliedBrightness (1.15f) : colours::panel); g.fillRoundedRectangle (r, 8); g.setColour (on ? Colours::white.withAlpha (0.25f) : colours::line); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.2f);
        g.setColour (on ? (c.getPerceivedBrightness() > 0.55f ? Colour (0xff1c1a17) : colours::ivory) : colours::faint); g.setFont (label (std::min (22.0f, r.getWidth() * 0.22f), true)); fitText (g, u8 (s->type->shortName), r.withTrimmedTop (r.getHeight() * 0.42f).reduced (4, 0), Justification::centred);
        DeviceArt::lampLight (g, { r.getCentreX(), r.getY() + r.getHeight() * 0.28f }, 6, on);
    }
}
void StageView::mouseDown (const MouseEvent& e)
{ for (int i = 0; i < kScenes; ++i) if (pads[(size_t) i].contains (e.position)) { rig.selectScene (i); return; } for (auto& [uid, r] : stomps) if (r.contains (e.position)) if (auto* s = rig.find (uid)) { rig.setOn (uid, ! s->block->on); repaint(); return; } }

// ------------------------------------------------------------------------------------------- Audio
AudioPanel::AudioPanel (Rig& r, AudioDeviceManager& d) : rig (r), devices (d), selector (d, 1, 2, 1, 2, true, false, false, false)
{
    selector.setSize (560, 460); view.setViewedComponent (&selector, false); view.setScrollBarsShown (true, false); addAndMakeVisible (view); close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (close);
    for (int i = 0; i < (int) GlobalAction::count; ++i)
    {
        auto* b = actions.add (new BarButton (u8 (Rig::actionName ((GlobalAction) i)))); b->size = 13.5f; b->setTooltip ("Pulsa y pisa el pedal que quieras usar. Pulsa otra vez para dejarla sin pedal");
        b->onClick = [this, i] { if (learning == i) { rig.cancelLearn(); rig.forget ((GlobalAction) i); learning = -1; } else { rig.learn ((GlobalAction) i); learning = i; } poll(); }; addAndMakeVisible (b);
    }
    poll();
}
void AudioPanel::poll()
{
    if (learning >= 0 && ! rig.isLearning()) learning = -1;
    for (int i = 0; i < actions.size(); ++i) { const int cc = rig.actionCc ((GlobalAction) i); actions[i]->setButtonText (learning == i ? String ("Pisa el pedal...") : u8 (Rig::actionName ((GlobalAction) i)) + (cc >= 0 ? "   CC " + String (cc) : String())); actions[i]->setToggleState (learning == i, dontSendNotification); }
    String s; if (auto* d = devices.getCurrentAudioDevice()) { const double rate = d->getCurrentSampleRate(); const int total = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples(); s = String (rate / 1000, 1) + " kHz, bloque de " + String (d->getCurrentBufferSizeSamples()) + " muestras. Latencia que declara el controlador: " + String (1000.0 * total / std::max (1.0, rate), 1) + " ms"; if (d->getActiveInputChannels().isZero()) s = u8 ("No hay ninguna entrada elegida: la guitarra no llegará a la aplicación."); } else s = u8 ("No hay ninguna interfaz de audio abierta.");
    if (s != status) { status = s; repaint(); }
}
void AudioPanel::resized()
{
    auto r = getLocalBounds().withSizeKeepingCentre (std::min (1000, getWidth() - 40), std::min (620, getHeight() - 30)); auto head = r.removeFromTop (44); close.setBounds (head.removeFromRight (100).withSizeKeepingCentre (100, 34)); r.removeFromTop (34);
    auto left = r.removeFromLeft (r.getWidth() * 62 / 100); view.setBounds (left); selector.setSize (left.getWidth() - 12, std::max (selector.getHeight(), 420)); r.removeFromLeft (24); r.removeFromTop (62); for (auto* b : actions) { b->setBounds (r.removeFromTop (34)); r.removeFromTop (6); }
}
void AudioPanel::paint (Graphics& g)
{
    g.fillAll (colours::stage); auto r = getLocalBounds().withSizeKeepingCentre (std::min (1000, getWidth() - 40), std::min (620, getHeight() - 30)); g.setColour (colours::ivory); g.setFont (label (25, true)); g.drawText ("Audio y MIDI", r.removeFromTop (44), Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (14)); g.drawFittedText (status, r.removeFromTop (24), Justification::centredLeft, 1);
    r.removeFromTop (10); auto right = r.withTrimmedLeft (r.getWidth() * 62 / 100 + 24); g.setColour (colours::ivory); g.setFont (label (17, true)); g.drawText ("Pedalera MIDI", right.removeFromTop (24), Justification::centredLeft); g.setColour (colours::dim); g.setFont (text (13.5f)); g.drawFittedText (u8 ("Program Change elige el preset por su número. Para el resto, pulsa una acción y pisa el pedal."), right.removeFromTop (38), Justification::topLeft, 2);
}
} // namespace gsc
