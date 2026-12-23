// Carga GuitarraSC.vst3 como lo haría un DAW: lo escanea, lo crea, procesa audio, automatiza, guarda y recupera su estado y abre su ventana.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <windows.h>

using namespace juce;

static int failures = 0, checks = 0;
static void check (bool ok, const String& what) { ++checks; if (! ok) { ++failures; std::printf ("  FALLA  %s\n", what.toRawUTF8()); std::fflush (stdout); } }
static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

struct Transport final : AudioPlayHead
{
    double bpm = 120;
    Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setIsPlaying (true); p.setTimeSignature (TimeSignature { 4, 4 }); p.setTimeInSamples (0); return p; }
};

// Nota pulsada cada medio segundo. Deja correr los mensajes entre bloques, como un DAW.
static AudioBuffer<float> play (AudioPluginInstance& p, double sr, int block, double seconds, MidiBuffer first = {})
{
    const int total = (int) (sr * seconds); AudioBuffer<float> out (2, total), b (2, block); double phase = 0;
    for (int at = 0; at < total; at += block)
    {
        const int n = std::min (block, total - at); b.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { const double t = std::fmod ((at + i) / sr, 0.5); phase += 110.0 / sr; const auto x = (float) (0.25 * std::exp (-5.0 * t) * std::sin (MathConstants<double>::twoPi * phase)); b.setSample (0, i, x); b.setSample (1, i, x); }
        MidiBuffer midi; if (at == 0) midi.swapWith (first); p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, at, b, c, 0, n);
        if ((at / block) % 40 == 0) pump (1);
    }
    return out;
}
static bool finite (const AudioBuffer<float>& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static float db (const AudioBuffer<float>& b) { return Decibels::gainToDecibels (b.getRMSLevel (0, b.getNumSamples() / 2, b.getNumSamples() / 2)); }
static AudioProcessorParameter* find (AudioPluginInstance& p, const String& name) { for (auto* x : p.getParameters()) if (x->getName (64) == name) return x; return nullptr; }

// Copia lo que la ventana del plugin tiene pintado, incluida la parte acelerada por GPU.
static Image grab (HWND w, int width, int height)
{
    HDC screen = GetDC (nullptr), dc = CreateCompatibleDC (screen); BITMAPINFO info {}; info.bmiHeader = { sizeof (BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }; void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection (dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0); auto* old = SelectObject (dc, bmp); PrintWindow (w, dc, 2 | 1); GdiFlush();
    Image img (Image::RGB, width, height, true, SoftwareImageType()); const auto* px = static_cast<const uint8*> (bits); for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) { const auto* q = px + (y * width + x) * 4; img.setPixelAt (x, y, Colour (q[2], q[1], q[0])); }
    SelectObject (dc, old); DeleteObject (bmp); DeleteDC (dc); ReleaseDC (nullptr, screen); return img;
}

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    const auto data = File::createTempFile ("gsc_vst3"); data.createDirectory(); SetEnvironmentVariableW (L"GUITARRASC_DATOS", data.getFullPathName().toWideCharPointer());
    {
        const ScopedJuceInitialiser_GUI ready; VST3PluginFormat format; OwnedArray<PluginDescription> found; const String path = String::fromUTF8 (argv[1]).replaceCharacter ('/', '\\');
        format.findAllTypesForFile (found, path); check (found.size() == 1, "el escaneo encuentra un plugin (" + String (found.size()) + ")"); if (found.isEmpty()) return 1;
        const auto& d = *found[0]; check (d.name == "GuitarraSC" && d.manufacturerName == "SC" && ! d.isInstrument, "se presenta como efecto GuitarraSC de SC (" + d.name + ", " + d.manufacturerName + ", " + d.category + ")");

        Transport transport; const auto open = [&] (double sr, int block) { String error; auto p = format.createInstanceFromDescription (d, sr, block, error); check (p != nullptr, "se crea a " + String (sr) + " Hz: " + error); if (p != nullptr) { p->setPlayHead (&transport); p->enableAllBuses(); p->setRateAndBufferSizeDetails (sr, block); p->prepareToPlay (sr, block); pump (150); } return p; };

        for (auto [sr, block] : { std::pair { 44100.0, 64 }, { 48000.0, 256 }, { 96000.0, 1024 } })
            if (auto p = open (sr, block)) { const auto o = play (*p, sr, block, 1.5); check (finite (o) && db (o) > -45 && o.getMagnitude (0, o.getNumSamples()) <= 1.0f, "suena a " + String (sr) + " Hz con bloques de " + String (block) + " (" + String (db (o), 1) + " dB)"); p->releaseResources(); }

        auto a = open (48000, 256); if (a == nullptr) return 1;
        auto* level = find (*a, "Salida"); auto* scene = find (*a, "Escena"); auto* bypass = find (*a, "Bloque 2"); check (level != nullptr && scene != nullptr && bypass != nullptr, "el DAW ve los parámetros"); if (level == nullptr || scene == nullptr || bypass == nullptr) return 1;

        // Automatización: el volumen baja 12 dB de verdad. Se compara con otra instancia recién abierta, porque un tono fijo dentro de una reverb modulada sube y baja solo.
        const auto to01 = [] (float v, float lo, float hi) { return (v - lo) / (hi - lo); };
        level->setValue (to01 (-12, -40, 12)); pump (150); const float lower = db (play (*a, 48000, 256, 1.5)), full = db (play (*open (48000, 256), 48000, 256, 1.5)); check (std::abs (full - lower - 12) < 0.1f, String::fromUTF8 ("automatizar Salida a −12 dB baja ") + String (full - lower, 2) + " dB");
        scene->setValue (1.0f / 7); play (*a, 48000, 256, 0.3); pump (150); check (scene->getCurrentValueAsText() == "2", "la escena cambia a la 2 (" + scene->getCurrentValueAsText() + ")");
        bypass->setValue (0); find (*a, "Bloque 4")->setValue (0); play (*a, 48000, 256, 0.3); pump (150);

        // Proyecto guardado y abierto en otra instancia.
        MemoryBlock state; a->getStateInformation (state); check (state.getSize() > 300, "guarda su estado (" + String ((int) state.getSize()) + " bytes)");
        if (auto b = open (48000, 256))
        {
            b->setStateInformation (state.getData(), (int) state.getSize()); pump (400); auto* s2 = find (*b, "Escena"); auto* l2 = find (*b, "Salida"); auto* k2 = find (*b, "Bloque 2");
            check (s2->getCurrentValueAsText() == "2", "recupera la escena (" + s2->getCurrentValueAsText() + ")"); check (std::abs (l2->getValue() - level->getValue()) < 0.002f, "recupera el volumen (" + String (l2->getValue(), 3) + " frente a " + String (level->getValue(), 3) + ")"); check (k2->getValue() < 0.5f, "recupera el bloque apagado");
            const float x = db (play (*a, 48000, 256, 1.5)), y = db (play (*b, 48000, 256, 1.5)); check (std::abs (x - y) < 0.1f, "las dos instancias suenan igual (" + String (x, 2) + " y " + String (y, 2) + " dB)");
            const char junk[] = "{\"preset\": [1, 2"; b->setStateInformation (junk, (int) sizeof junk); pump (100); check (finite (play (*b, 48000, 256, 0.3)), "un estado dañado no lo rompe");
        }

        // Ventana: fuera de la vista, tamaño mínimo respetado y algo pintado.
        std::unique_ptr<AudioProcessorEditor> editor (a->createEditorIfNeeded()); check (editor != nullptr, "tiene ventana propia");
        if (editor != nullptr)
        {
            check (editor->getWidth() >= 1040 && editor->getHeight() >= 660, "la ventana abre a " + String (editor->getWidth()) + "x" + String (editor->getHeight())); editor->setTopLeftPosition (-9000, 100); editor->addToDesktop (ComponentPeer::windowIsTemporary); editor->setVisible (true);
            for (int i = 0; i < 4; ++i) { play (*a, 48000, 256, 0.2); pump (150); }
            const auto shot = grab ((HWND) editor->getWindowHandle(), editor->getWidth(), editor->getHeight()); std::set<uint32> colours; for (int y = 0; y < shot.getHeight(); y += 7) for (int x = 0; x < shot.getWidth(); x += 7) colours.insert (shot.getPixelAt (x, y).getARGB()); check (colours.size() > 200, "la ventana pinta la interfaz (" + String ((int) colours.size()) + " colores)");
            if (argc > 2) { const auto f = File (String::fromUTF8 (argv[2])).getChildFile ("12-vst3.png"); f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream s (f); if (s.openedOk()) PNGImageFormat().writeImageToStream (shot, s); }
            a->editorBeingDeleted (editor.get()); editor.reset(); pump (50);
            for (int i = 0; i < 3; ++i) { std::unique_ptr<AudioProcessorEditor> again (a->createEditorIfNeeded()); again->addToDesktop (ComponentPeer::windowIsTemporary); again->setTopLeftPosition (-9000, 100); again->setVisible (true); pump (60); a->editorBeingDeleted (again.get()); } check (finite (play (*a, 48000, 256, 0.3)), "abrir y cerrar la ventana no corta el audio");
        }
        a->releaseResources(); a.reset(); pump (50);
    }
    data.deleteRecursively(); std::printf ("%d comprobaciones, %d fallos\n", checks, failures); return failures == 0 ? 0 : 1;
}
