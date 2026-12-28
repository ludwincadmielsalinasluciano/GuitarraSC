#include "ui/ScreenFit.h"
#include <juce_audio_utils/juce_audio_utils.h>
#if JUCE_WINDOWS
 #include <windows.h>
#endif

using namespace juce;

#if JUCE_WINDOWS
extern "C" __declspec (dllimport) HRESULT __stdcall DwmSetWindowAttribute (HWND, DWORD, LPCVOID, DWORD);
#endif

namespace
{
// La barra de título de Windows, del mismo color que el fondo. En Windows 10 solo se oscurece.
void tintTitleBar (Component& window)
{
   #if JUCE_WINDOWS
    if (auto* peer = window.getPeer())
    {
        const auto handle = (HWND) peer->getNativeHandle(); const auto colour = [] (Colour c) { return (COLORREF) (c.getRed() | (c.getGreen() << 8) | (c.getBlue() << 16)); };
        const BOOL dark = TRUE; const COLORREF bar = colour (gsc::colours::canvas), ink = colour (gsc::colours::dim); constexpr DWORD darkMode = 20, captionColour = 35, textColour = 36;
        DwmSetWindowAttribute (handle, darkMode, &dark, sizeof dark); DwmSetWindowAttribute (handle, captionColour, &bar, sizeof bar); DwmSetWindowAttribute (handle, textColour, &ink, sizeof ink);
    }
   #else
    ignoreUnused (window);
   #endif
}

// Une la interfaz de audio y los puertos MIDI con el motor.
class AudioHost final : private AudioIODeviceCallback, private MidiInputCallback
{
public:
    explicit AudioHost (gsc::Rig& r) : rig (r) {}
    ~AudioHost() override { stop(); }

    String start (const XmlElement* saved)
    {
        String error;
        if (saved != nullptr) error = devices.initialise (2, 2, saved, true);
        else
        {
            // Primera vez: Windows Audio en modo de baja latencia y bloques cortos.
            devices.initialise (0, 0, nullptr, false);
            for (auto* t : devices.getAvailableDeviceTypes()) if (t->getTypeName() == "Windows Audio (Low Latency Mode)") devices.setCurrentAudioDeviceType (t->getTypeName(), false);     // sin marcarlo como elegido: si no, se guardaría una interfaz vacía
            AudioDeviceManager::AudioDeviceSetup s; s.sampleRate = 48000; s.bufferSize = 128;
            // Con los nombres puestos se abre a la primera. Sin ellos JUCE prueba parejas y cada intento puede costar casi un segundo.
            if (auto* t = devices.getCurrentDeviceTypeObject()) { s.outputDeviceName = t->getDeviceNames (false)[t->getDefaultDeviceIndex (false)]; s.inputDeviceName = t->getDeviceNames (true)[t->getDefaultDeviceIndex (true)]; }
            error = devices.initialise (2, 2, nullptr, true, {}, &s);
            if (error.isNotEmpty() || devices.getCurrentAudioDevice() == nullptr) { s.outputDeviceName = s.inputDeviceName = {}; error = devices.initialise (2, 2, nullptr, true, {}, &s); }
        }
        devices.addAudioCallback (this); devices.addMidiInputDeviceCallback ({}, this);
        return error;
    }
    void stop() { devices.removeMidiInputDeviceCallback ({}, this); devices.removeAudioCallback (this); devices.closeAudioDevice(); }

    AudioDeviceManager devices;
    String inputDevice;                     // aparato con el que se activó la entrada
    std::atomic<int> callbacks { 0 };

private:
    void audioDeviceAboutToStart (AudioIODevice* d) override
    {
        // Si la interfaz se desconecta, Windows pasa al micrófono del equipo. La entrada se apaga para que no acople por los altavoces.
        if (const auto now = devices.getAudioDeviceSetup().inputDeviceName; now != inputDevice) { rig.engine.inputEnabled = false; inputDevice = now; }
        if (MessageManager::getInstance()->isThisTheMessageThread()) rig.reprepare (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
        else rig.engine.prepare (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
    }
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n, const AudioIODeviceCallbackContext&) override { callbacks.fetch_add (1, std::memory_order_relaxed); rig.engine.process (in, numIn, out, numOut, n); }
    void handleIncomingMidiMessage (MidiInput*, const MidiMessage& m) override { rig.midiIn (m); }
    gsc::Rig& rig;
};

struct Window final : DocumentWindow
{
    explicit Window (std::unique_ptr<gsc::FittedView> v) : DocumentWindow ("GuitarraSC", gsc::colours::canvas, allButtons), view (v->view)
    {
        setUsingNativeTitleBar (true); view.onStage = [this] (bool on) { MessageManager::callAsync ([safe = SafePointer<Window> (this), on] { if (safe) safe->setFullScreen (on); }); };
        setContentOwned (v.release(), true); setResizable (true, true); setResizeLimits (gsc::FittedView::minWidth, gsc::FittedView::minHeight, 8000, 5000);
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    void focusGained (FocusChangeType) override { view.grabKeyboardFocus(); }      // las teclas funcionan desde el primer momento
    gsc::MainView& view;
};


String spanish()
{
    static constexpr std::pair<const char*, const char*> words[] {
        { "none", "ninguna" }, { "Audio device type:", "Tipo de audio:" }, { "Device:", "Interfaz:" }, { "Output:", "Salida:" }, { "Input:", "Entrada:" }, { "Test", "Probar" }, { "Plays a test tone", "Suena un tono de prueba" },
        { "Sample rate:", "Frecuencia:" }, { "Audio buffer size:", "Tamaño de bloque:" }, { "Active output channels:", "Canales de salida:" }, { "Active input channels:", "Canales de entrada:" },
        { "(no audio output channels found)", "(no hay canales de salida)" }, { "(no audio input channels found)", "(no hay canales de entrada)" }, { "Control Panel", "Panel del controlador" }, { "Opens the device's own control panel", "Abre el panel del propio controlador" },
        { "Reset Device", "Reiniciar interfaz" }, { "Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel", "Reinicia la interfaz. A veces hace falta tras cambiar algo en su panel" },
        { "Show advanced settings...", "Más opciones..." }, { "Error when trying to open audio device!", "No se pudo abrir la interfaz de audio" }, { "No MIDI inputs available", "No hay entradas MIDI" }, { "Active MIDI inputs:", "Entradas MIDI:" },
        { "OK", "Aceptar" }, { "Cancel", "Cancelar" }, { "Yes", "Sí" }, { "No", "No" }, { "cut", "cortar" }, { "copy", "copiar" }, { "paste", "pegar" }, { "delete", "borrar" }, { "select all", "seleccionar todo" }, { "undo", "deshacer" }, { "redo", "rehacer" } };
    String s ("language: Spanish\n"); for (auto& [en, es] : words) s << String (en).quoted() << " = " << gsc::u8 (es).quoted() << "\n"; return s;
}
} // namespace

class GuitarraApp final : public JUCEApplication
{
public:
    const String getApplicationName() override { return "GuitarraSC"; }
    const String getApplicationVersion() override { return GSC_VERSION; }
    bool moreThanOneInstanceAllowed() override { return getCommandLineParameters().trimStart().startsWith ("--"); }      // los modos de consola no abren ventana
    void anotherInstanceStarted (const String&) override { if (window) window->toFront (true); }

    void initialise (const String&) override
    {
       #if JUCE_WINDOWS && defined (__AVX2__)
        // SystemStats::hasAVX2() de JUCE responde siempre que no con MinGW; se pregunta al compilador.
       #if defined (__clang__) || defined (__GNUC__)
        __builtin_cpu_init(); const bool supported = __builtin_cpu_supports ("avx2") && __builtin_cpu_supports ("fma");
       #else
        const bool supported = SystemStats::hasAVX2();
       #endif
        if (! supported) { MessageBoxW (nullptr, L"GuitarraSC necesita un procesador con AVX2 (Intel de 4.ª generación o AMD Ryzen en adelante).", L"GuitarraSC", MB_ICONERROR); quit(); return; }
       #endif
        look = std::make_unique<gsc::Look>(); LookAndFeel::setDefaultLookAndFeel (look.get()); LocalisedStrings::setCurrentMappings (new LocalisedStrings (spanish(), false));     // textos propios de JUCE: selector de audio y diálogos
        const auto args = getCommandLineParameterArray();
        if (args.size() >= 2 && args[0] == "--capturas") { setApplicationReturnValue (screenshots (File::getCurrentWorkingDirectory().getChildFile (args[1].unquoted()))); quit(); return; }
        if (args.size() >= 3 && args[0] == "--procesar") { setApplicationReturnValue (render (args)); quit(); return; }

        if (args.size() >= 2 && args[0] == "--interfaces") { setApplicationReturnValue (report (File::getCurrentWorkingDirectory().getChildFile (args[1].unquoted()))); quit(); return; }

        settings = std::make_unique<PropertiesFile> (gsc::settingsOptions ("GuitarraSC"));
        engine = std::make_unique<gsc::Engine>(); engine->prepare (48000, 128); loadGlobals();
        rig = std::make_unique<gsc::Rig> (*engine, gsc::defaultLibrary(), settings.get()); audio = std::make_unique<AudioHost> (*rig); audio->inputDevice = settings->getValue ("entrada_aparato");

        int first = 0; const auto last = settings->getValue ("ultimo_preset"); for (int i = 0; i < (int) rig->presets().size(); ++i) if (rig->presets()[(size_t) i].name == last) first = i; rig->loadPreset (first);
        window = std::make_unique<Window> (std::make_unique<gsc::FittedView> (*rig, &audio->devices));
        if (! window->restoreWindowStateFromString (settings->getValue ("ventana"))) { auto room = juce::Rectangle<int> (1240, 780); if (const auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) room = d->userArea.reduced (40, 50); window->centreWithSize (std::clamp (room.getWidth(), 1040, 1440), std::clamp (room.getHeight(), 660, 900)); }
        window->setVisible (true); tintTitleBar (*window); window->view.grabKeyboardFocus();
        Timer::callAfterDelay (80, [this] { if (audio != nullptr) openAudio(); });      // abrir la interfaz puede tardar segundos: primero, la ventana
    }
    void openAudio()
    {
        const auto saved = settings->getXmlValue ("audio"); const auto error = audio->start (saved.get());
        if (error.isNotEmpty()) AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon).withTitle ("No se pudo abrir el audio").withMessage (error + gsc::u8 ("\n\nElige otra interfaz en Audio.")).withButton ("Entendido"), nullptr);
    }

    void shutdown() override
    {
        if (settings != nullptr && audio != nullptr)
        {
            if (const auto xml = audio->devices.createStateXml()) settings->setValue ("audio", xml.get());
            settings->setValue ("entrada_aparato", audio->inputDevice);
            if (window != nullptr && ! window->isFullScreen()) settings->setValue ("ventana", window->getWindowStateAsString());
            saveGlobals();
        }
        if (audio) audio->stop(); if (engine) engine->stopRecording();
        window.reset(); audio.reset(); rig.reset(); engine.reset(); if (settings) settings->saveIfNeeded(); settings.reset(); LookAndFeel::setDefaultLookAndFeel (nullptr); look.reset();
    }
    void systemRequestedQuit() override
    {
        if (rig == nullptr || ! rig->isModified()) { quit(); return; }
        AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon).withTitle ("Cambios sin guardar").withMessage (gsc::u8 ("El preset «") + rig->name() + gsc::u8 ("» tiene cambios. Si sales ahora se pierden.")).withButton ("Volver").withButton ("Salir sin guardar"), [this] (int r) { if (r != 1) quit(); });
    }

private:
    void loadGlobals()
    {
        auto& e = *engine; auto& s = *settings; e.inputEnabled = s.getBoolValue ("entrada_activada", false); e.inputChannel = std::clamp (s.getIntValue ("entrada_canal", 0), 0, 2);
        const auto f = [&] (const char* k, std::atomic<float>& a, float lo, float hi) { a = std::clamp ((float) s.getDoubleValue (k, a.load()), lo, hi); };
        f ("entrada_db", e.inputGainDb, -24, 24); f ("interfaz_dbu", e.interfaceDbu, 0, 24); f ("salida_db", e.outputGainDb, -40, 12); f ("puerta_umbral", e.gateThresholdDb, -90, -20); f ("puerta_cierre", e.gateReleaseMs, 10, 600);
        e.gateOn = s.getBoolValue ("puerta", true); e.limiterOn = s.getBoolValue ("proteccion", true);
    }
    void saveGlobals()
    {
        auto& e = *engine; auto& s = *settings; s.setValue ("entrada_activada", e.inputEnabled.load()); s.setValue ("entrada_canal", e.inputChannel.load()); s.setValue ("entrada_db", e.inputGainDb.load()); s.setValue ("interfaz_dbu", e.interfaceDbu.load());
        s.setValue ("salida_db", e.outputGainDb.load()); s.setValue ("puerta_umbral", e.gateThresholdDb.load()); s.setValue ("puerta_cierre", e.gateReleaseMs.load()); s.setValue ("puerta", e.gateOn.load()); s.setValue ("proteccion", e.limiterOn.load());
    }

    // GuitarraSC --procesar entrada.wav salida.wav [nombre del preset o archivo .gsc]
    static int render (const StringArray& args)
    {
        const auto cwd = File::getCurrentWorkingDirectory(); AudioFormatManager formats; formats.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (cwd.getChildFile (args[1].unquoted()))); if (reader == nullptr) return 2;
        gsc::Engine e; e.prepare (reader->sampleRate, 256); gsc::Rig r (e, gsc::defaultLibrary(), nullptr); const auto wanted = args.size() > 3 ? args[3].unquoted() : String(); bool ok = false;
        if (cwd.getChildFile (wanted).existsAsFile()) ok = r.loadJson (cwd.getChildFile (wanted).loadFileAsString(), true);
        else for (auto& p : r.presets()) if (! ok && (wanted.isEmpty() || p.name.equalsIgnoreCase (wanted))) ok = r.loadJson (p.isFactory() ? p.factoryJson : p.file.loadFileAsString(), true);
        if (! ok) return 3;
        const int total = (int) reader->lengthInSamples, tail = (int) (reader->sampleRate * 3); AudioBuffer<float> in ((int) reader->numChannels, total + tail), out (2, total + tail); in.clear(); reader->read (&in, 0, total, 0, true, true);
        for (int p = 0; p < total + tail; p += 256) { const int n = std::min (256, total + tail - p); const float* i[] { in.getReadPointer (0, p), in.getReadPointer (in.getNumChannels() > 1 ? 1 : 0, p) }; float* o[] { out.getWritePointer (0, p), out.getWritePointer (1, p) }; e.process (i, 2, o, 2, n); }
        const auto target = cwd.getChildFile (args[2].unquoted()); target.deleteFile(); std::unique_ptr<OutputStream> s (target.createOutputStream()); if (s == nullptr) return 4; WavAudioFormat wav;
        auto w = wav.createWriterFor (s, AudioFormatWriterOptions().withSampleRate (reader->sampleRate).withNumChannels (2).withBitsPerSample (24)); return w != nullptr && w->writeFromAudioSampleBuffer (out, 0, total + tail) ? 0 : 5;
    }

    // Escribe qué interfaces ve la aplicación y cuál abre por defecto. Sirve para pedir ayuda con un equipo que no suena.
    static int report (const File& target)
    {
        const auto t0 = Time::getMillisecondCounterHiRes(); gsc::Engine e; e.prepare (48000, 128); const auto lib = File::createTempFile ("gsc_interfaces"); gsc::Rig r (e, lib, nullptr); AudioHost host (r); const auto error = host.start (nullptr); const auto opened = Time::getMillisecondCounterHiRes() - t0; String s;
        host.callbacks = 0; MessageManager::getInstance()->runDispatchLoopUntil (1000); const int calls = host.callbacks;
        for (auto* t : host.devices.getAvailableDeviceTypes()) s << t->getTypeName() << "\n  Salidas: " << t->getDeviceNames (false).joinIntoString (" | ") << "\n  Entradas: " << t->getDeviceNames (true).joinIntoString (" | ") << "\n";
        s << "\nAbierta en " << roundToInt (opened) << " ms. Error: " << (error.isEmpty() ? String ("ninguno") : error) << "\n";
        if (auto* d = host.devices.getCurrentAudioDevice()) { const auto setup = host.devices.getAudioDeviceSetup(); s << d->getTypeName() << ": " << setup.outputDeviceName << " / " << setup.inputDeviceName << "\n" << d->getCurrentSampleRate() << " Hz, bloque " << d->getCurrentBufferSizeSamples() << ", latencia declarada " << d->getInputLatencyInSamples() << " + " << d->getOutputLatencyInSamples() << " muestras, cortes " << d->getXRunCount() << "\nLlamadas en un segundo: " << calls << "\n"; }
        host.stop(); lib.deleteRecursively(); return target.replaceWithText (s) && calls > 0 ? 0 : 1;
    }

    // Dibuja las pantallas a PNG sin abrir ventana ni tocar el audio. La usan las pruebas y el README.
    static int screenshots (const File& dir)
    {
        dir.createDirectory(); const auto lib = File::createTempFile ("gsc_capturas"); lib.createDirectory(); int written = 0;
        {
            gsc::Engine e; e.prepare (48000, 128); gsc::Rig r (e, lib, nullptr); AudioDeviceManager none; gsc::FittedView whole (r, &none); auto& v = whole.view; double phase = 0; auto* mm = MessageManager::getInstance();
            const auto feed = [&] (double hz, int ms) { std::vector<float> x (128), l (128), rr (128); for (int b = 0; b < ms * 48 / 128; ++b) { for (auto& a : x) { phase += hz / 48000; a = (float) (0.16 * std::sin (MathConstants<double>::twoPi * phase) + 0.08 * std::sin (MathConstants<double>::twoPi * phase * 2)); } const float* i[] { x.data() }; float* o[] { l.data(), rr.data() }; e.process (i, 1, o, 2, 128); } };
            const auto shot = [&] (const char* name, int w, int h) { whole.setSize (w, h); feed (110, 400); for (int i = 0; i < 12; ++i) { feed (110, 30); v.tick(); } mm->runDispatchLoopUntil (20); const auto img = whole.createComponentSnapshot (whole.getLocalBounds()); const auto f = dir.getChildFile (String (name) + ".png"); f.deleteFile(); FileOutputStream s (f); if (s.openedOk() && PNGImageFormat().writeImageToStream (img, s) && img.getWidth() == w) ++written; };
            const auto preset = [&] (const char* name) { for (int i = 0; i < (int) r.presets().size(); ++i) if (r.presets()[(size_t) i].name == gsc::u8 (name)) { r.loadPreset (i); mm->runDispatchLoopUntil (300); return; } };
            const auto pick = [&] (const char* type) { for (auto& s : r.slots()) if (std::strcmp (s.type->id, type) == 0) { v.selectForTest ({ gsc::Selection::Kind::block, s.uid }); return; } };
            using Page = gsc::MainView::Page;
            const auto require = [&] (bool ok, const char* what) { if (! ok) { written = -100; Logger::writeToLog (String ("Falla: ") + gsc::u8 (what)); } };
            r.loadPreset (2); mm->runDispatchLoopUntil (300); require (v.selected() == gsc::Selection {} && v.boardForTest().isVisible(), "al abrir se ve la pedalera"); shot ("01-principal", 1240, 780); v.setLibrary (true); shot ("21-biblioteca", 1240, 780); v.setLibrary (true, 3); shot ("22-bloques", 1240, 780); v.setLibrary (false, 0); pick ("delay"); require (! v.boardForTest().isVisible(), "el panel ocupa el sitio de la pedalera"); shot ("02-delay", 1240, 780); pick ("cabina"); shot ("03-cabina", 1240, 780);
            preset ("Ritmo moderno"); pick ("eq"); shot ("04-ecualizador", 1240, 780); preset ("Lienzo para NAM"); pick ("nam"); shot ("05-nam", 1240, 780); preset ("Solo cantado"); pick ("overdrive"); shot ("06-pedal", 1240, 780);
            v.selectForTest ({ gsc::Selection::Kind::input, 0 }); shot ("07-entrada", 1240, 780); v.setPage (Page::tuner); shot ("08-afinador", 1240, 780); v.setPage (Page::stage); shot ("09-escenario", 1366, 768); v.setPage (Page::audio); shot ("10-audio", 1240, 780); v.setPage (Page::rig);
            e.inputEnabled = false; preset ("Cristal limpio"); while (r.canAdd()) r.addBlock (r.slots().size() % 2 ? "phaser" : "boost", 1); pick ("compresor"); for (int i = 0; i < 20; ++i) v.tick(); shot ("11-minima-llena", 1040, 660); e.inputEnabled = true;
            preset ("Dos amplis en estéreo"); pick ("unir"); shot ("12-caminos", 1240, 780); pick ("separar"); shot ("13-separar", 1240, 780); preset ("Colchón sostenido"); for (auto& s : r.slots()) if (s.type->stomp != nullptr) r.pressBlock (s.uid); pick ("sostener"); shot ("14-sostener", 1240, 780);
            r.setFootMode (gsc::FootMode::pedals); v.setPage (Page::stage); shot ("15-escenario-pedales", 1366, 768); r.setFootMode (gsc::FootMode::presets); shot ("16-escenario-presets", 1366, 768); r.setFootMode (gsc::FootMode::scenes); v.setPage (Page::rig);
            {   // Igualador con una referencia inventada: ruido más grave que la señal de prueba.
                const auto outside = File::createTempFile ("gsc_descargas"); outside.createDirectory(); const auto wav = outside.getChildFile (gsc::u8 ("Guitarra de estudio.wav")); { std::unique_ptr<OutputStream> s (wav.createOutputStream().release()); WavAudioFormat f; auto w = f.createWriterFor (s, AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (1).withBitsPerSample (24)); AudioBuffer<float> b (1, 96000); Random rng (3); float y = 0; for (int i = 0; i < 96000; ++i) { y += 0.12f * (rng.nextFloat() - 0.5f - y); b.setSample (0, i, y); } if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, 96000); }
                preset ("Cristal limpio"); const auto match = r.addBlock ("igualar", 0); whole.setSize (1240, 780); v.selectForTest ({ gsc::Selection::Kind::block, match }); v.dropForTest ({ wav.getFullPathName() }, { 620, 600 }); mm->runDispatchLoopUntil (400);     // soltar en el panel abierto
                if (const auto* s = r.find (match); s == nullptr || ! s->file.startsWith ("Referencias/") || ! s->block->file.loaded || r.slots().size() != 5) require (false, "soltar una grabación en el Igualador");
                outside.deleteRecursively(); shot ("17-igualador", 1240, 780); r.setParam (match, 0, 1); std::vector<float> x (128), l (128), rr (128); Random rng (5); for (int k = 0; k < 17 * 375; ++k) { for (auto& a : x) a = 0.2f * (rng.nextFloat() - 0.5f); const float* i[] { x.data() }; float* o[] { l.data(), rr.data() }; e.process (i, 1, o, 2, 128); } shot ("18-igualador-listo", 1240, 780);
            }
            {   // Arrastrar con el ratón: el compresor pasa al camino B, entre el pedal y el ampli.
                preset ("Dos amplis en estéreo"); whole.setSize (1240, 780); v.setVisible (true); auto& target_ = v.chainForTest(); auto* target = &target_; const auto box = [&] (const char* type, bool lower) { for (auto& x : r.slots()) if (std::strcmp (x.type->id, type) == 0 && x.lower == lower) return target_.boxOf (x.uid); return juce::Rectangle<float>(); };
                const auto from = box ("compresor", false), left = box ("overdrive", true), right = box ("amp", true), origin_ = from.withHeight (from.getHeight() * 0.3f); const auto origin = origin_.getCentre(), end = Point<float> ((left.getRight() + right.getX()) * 0.5f, left.getCentreY());
                const auto mouse = [&] (Point<float> at) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys::leftButtonModifier, MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY, target, target, Time::getCurrentTime(), origin, Time::getCurrentTime(), 1, at != origin); };
                target->mouseDown (mouse (origin)); for (int i = 1; i <= 8; ++i) target->mouseDrag (mouse (origin + (end - origin) * ((float) i / 8))); shot ("20-arrastrar", 1240, 780); target->mouseUp (mouse (end));
                String order; for (auto& x : r.slots()) order << (x.lower ? "b:" : "") << x.type->id << " "; require (order == "separar amp cabina b:overdrive b:compresor b:amp b:cabina unir reverb ", "arrastrar el compresor al camino B");
            }
            {   // Al cambiar de aparato, el panel se pone el nombre y el color del nuevo.
                preset ("Metal en V"); pick ("amp"); shot ("25-ampli", 1240, 780); pick ("eq5"); shot ("26-grafico", 1240, 780); pick ("amp"); const auto uid = v.selected().uid; r.setParam (uid, 0, 9); for (int i = 0; i < 4; ++i) v.tick(); require (v.panelForTest().shownTitle() == "Naranja", "el panel cambia con el aparato"); shot ("27-otro-ampli", 1240, 780);
            }
            preset ("Dos amplis en estéreo"); while (r.canAdd()) r.addBlock ("eq", 3, {}, r.slots().size() % 2 == 0); shot ("19-caminos-llenos", 1040, 660);
            {   // Teclas y pulsadores: el número pisa el pulsador que se ve; con un panel abierto, elige escena.
                preset ("Dos amplis en estéreo"); v.selectForTest ({}); r.setFootMode (gsc::FootMode::pedals); const auto* foot = r.onFoot (0); const bool was = foot != nullptr && foot->block->on; v.keyPressed (KeyPress ('1', {}, '1')); require (foot != nullptr && foot->block->on != was && r.scene() == 0, "la tecla 1 pisa el pulsador 1");
                pick ("reverb"); v.keyPressed (KeyPress ('2', {}, '2')); require (r.scene() == 1, "con el panel abierto, la tecla 2 elige la escena 2"); v.keyPressed (KeyPress (KeyPress::escapeKey)); require (v.selected() == gsc::Selection {} && v.boardForTest().isVisible(), "Esc vuelve a la pedalera");
                v.keyPressed (KeyPress ('m', {}, 'm')); require (r.footMode() == gsc::FootMode::scenes, "M cambia de modo"); shot ("23-ancha", 1720, 1000);
                v.foldForTest(); require (! v.boardForTest().isVisible(), "la pedalera se oculta"); v.keyPressed (KeyPress ('3', {}, '3')); require (r.scene() == 2, "con la pedalera oculta, la tecla 3 elige la escena 3"); shot ("24-oculta", 1240, 780); v.foldForTest(); require (v.boardForTest().isVisible(), "y vuelve a mostrarse");
            }
        }
        lib.deleteRecursively(); return written == 27 ? 0 : 1;
    }

    std::unique_ptr<gsc::Look> look; std::unique_ptr<PropertiesFile> settings; std::unique_ptr<gsc::Engine> engine; std::unique_ptr<gsc::Rig> rig; std::unique_ptr<AudioHost> audio; std::unique_ptr<Window> window;
};
START_JUCE_APPLICATION (GuitarraApp)
