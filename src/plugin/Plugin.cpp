#include "ui/ScreenFit.h"
#include <juce_audio_processors/juce_audio_processors.h>

using namespace juce;

// Envoltura VST3 del mismo motor. Los controles globales, la escena y el encendido de cada bloque se pueden automatizar.
class GuitarraPlugin final : public AudioProcessor, private Timer
{
public:
    GuitarraPlugin() : AudioProcessor (BusesProperties().withInput ("Entrada", AudioChannelSet::stereo()).withOutput ("Salida", AudioChannelSet::stereo()))
    {
        settings = std::make_unique<PropertiesFile> (gsc::settingsOptions ("GuitarraSC-VST3"));
        engine.prepare (48000, 512); rig = std::make_unique<gsc::Rig> (engine, gsc::defaultLibrary(), settings.get());
        const auto level = [this] (const char* id, const char* name, float lo, float hi, std::atomic<float>& target) { auto* p = new AudioParameterFloat (ParameterID { id, 1 }, gsc::u8 (name), NormalisableRange<float> (lo, hi), target.load(), AudioParameterFloatAttributes().withLabel ("dB")); addParameter (p); floats.push_back ({ p, &target, target.load(), target.load() }); };
        level ("entrada", "Entrada", -24, 24, engine.inputGainDb); level ("salida", "Salida", -40, 12, engine.outputGainDb); level ("umbral", "Umbral de la puerta", -90, -20, engine.gateThresholdDb);
        addParameter (scene = new AudioParameterChoice (ParameterID { "escena", 1 }, "Escena", { "1", "2", "3", "4", "5", "6", "7", "8" }, 0));
        for (int i = 0; i < gsc::kMaxBlocks; ++i) { auto* p = new AudioParameterBool (ParameterID { "bloque" + String (i + 1), 1 }, "Bloque " + String (i + 1), true); addParameter (p); blocks.push_back (p); }
        for (auto& p : rig->presets()) if (p.isFactory()) { rig->loadJson (p.factoryJson, true); break; }
        remember(); startTimerHz (30);
    }
    ~GuitarraPlugin() override { stopTimer(); }

    const String getName() const override { return "GuitarraSC"; }
    void prepareToPlay (double sr, int n) override { rig->reprepare (sr, n); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet(); return out == AudioChannelSet::stereo() && (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo()); }
    void processBlock (AudioBuffer<float>& b, MidiBuffer& midi) override
    {
        for (const auto m : midi) rig->midiIn (m.getMessage());
        if (auto* head = getPlayHead()) if (const auto pos = head->getPosition()) if (const auto bpm = pos->getBpm()) engine.shared.bpm.store ((float) *bpm, std::memory_order_relaxed);
        engine.process (b.getArrayOfReadPointers(), getTotalNumInputChannels(), b.getArrayOfWritePointers(), std::min (2, b.getNumChannels()), b.getNumSamples());
    }
    using AudioProcessor::processBlock;
    double getTailLengthSeconds() const override { return 8.0; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return "GuitarraSC"; } void changeProgramName (int, const String&) override {}

    void getStateInformation (MemoryBlock& out) override
    {
        const std::unique_ptr<MessageManagerLock> lock (MessageManager::getInstance()->isThisTheMessageThread() ? nullptr : new MessageManagerLock());
        auto* o = new DynamicObject(); o->setProperty ("preset", JSON::parse (rig->toJson())); o->setProperty ("entrada_db", engine.inputGainDb.load()); o->setProperty ("salida_db", engine.outputGainDb.load()); o->setProperty ("umbral", engine.gateThresholdDb.load()); o->setProperty ("cierre", engine.gateReleaseMs.load());
        o->setProperty ("puerta", engine.gateOn.load()); o->setProperty ("proteccion", engine.limiterOn.load()); o->setProperty ("dbu", engine.interfaceDbu.load()); o->setProperty ("canal", engine.inputChannel.load());
        const auto s = JSON::toString (var (o), true); out.replaceAll (s.toRawUTF8(), s.getNumBytesAsUTF8());
    }
    void setStateInformation (const void* data, int size) override
    {
        const auto j = JSON::parse (String::fromUTF8 (static_cast<const char*> (data), size)); if (! j.isObject()) return;
        const std::unique_ptr<MessageManagerLock> lock (MessageManager::getInstance()->isThisTheMessageThread() ? nullptr : new MessageManagerLock());
        const auto num = [&] (const char* k, std::atomic<float>& a, float lo, float hi) { if (j.hasProperty (k)) a = std::clamp ((float) (double) j[k], lo, hi); };
        num ("entrada_db", engine.inputGainDb, -24, 24); num ("salida_db", engine.outputGainDb, -40, 12); num ("umbral", engine.gateThresholdDb, -90, -20); num ("cierre", engine.gateReleaseMs, 10, 600); num ("dbu", engine.interfaceDbu, 0, 24);
        if (j.hasProperty ("puerta")) engine.gateOn = (bool) j["puerta"]; if (j.hasProperty ("proteccion")) engine.limiterOn = (bool) j["proteccion"]; if (j.hasProperty ("canal")) engine.inputChannel = std::clamp ((int) j["canal"], 0, 2);
        rig->restoreState (JSON::toString (j["preset"])); push();
    }

    struct Editor final : AudioProcessorEditor
    {
        explicit Editor (GuitarraPlugin& p) : AudioProcessorEditor (p), view (*p.rig, nullptr) { addAndMakeVisible (view); setResizable (true, true); setResizeLimits (gsc::FittedView::minWidth, gsc::FittedView::minHeight, 5200, 3000); setSize (1160, 720); }
        void resized() override { view.setBounds (getLocalBounds()); }
        gsc::FittedView view;
    };
    AudioProcessorEditor* createEditor() override { return new Editor (*this); }

private:
    struct Linked { AudioParameterFloat* param; std::atomic<float>* target; float lastParam, lastTarget; };
    void remember() { for (auto& f : floats) { f.lastParam = f.param->get(); f.lastTarget = f.target->load(); } lastScene = scene->getIndex(); lastBlocks.clear(); for (auto* b : blocks) lastBlocks.push_back (b->get()); }
    void push()      // de la interfaz o el proyecto hacia el DAW
    {
        for (auto& f : floats) if (std::abs (f.param->get() - f.target->load()) > 1.0e-4f) *f.param = f.target->load();
        if (scene->getIndex() != rig->scene()) *scene = rig->scene();
        for (size_t i = 0; i < blocks.size(); ++i) { const bool on = i >= rig->slots().size() || rig->slots()[i].block->on.load(); if (blocks[i]->get() != on) *blocks[i] = on; }
        remember();
    }
    void timerCallback() override
    {
        // Primero lo que movió el DAW; después se le informa de lo que cambió en la ventana.
        for (auto& f : floats) if (f.param->get() != f.lastParam) f.target->store (f.param->get());
        if (scene->getIndex() != lastScene) rig->selectScene (scene->getIndex());
        for (size_t i = 0; i < blocks.size() && i < rig->slots().size(); ++i) if (blocks[i]->get() != lastBlocks[i]) rig->setOn (rig->slots()[i].uid, blocks[i]->get());
        push();
    }
    gsc::Engine engine; std::unique_ptr<PropertiesFile> settings; std::unique_ptr<gsc::Rig> rig; std::vector<Linked> floats; AudioParameterChoice* scene = nullptr; std::vector<AudioParameterBool*> blocks; int lastScene = 0; std::vector<bool> lastBlocks;
};
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GuitarraPlugin(); }
