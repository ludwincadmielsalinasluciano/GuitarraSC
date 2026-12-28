#pragma once
#include "engine/Rig.h"
#include "ui/ScreenFit.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <windows.h>

// Herramientas para revisar el aspecto. No son pruebas: se usan a mano antes y después de cambiar la interfaz.
//   gsc_tests vistas <carpeta>     dibuja la ventana con el tamaño y la escala de varias pantallas
//   gsc_tests cpu [segundos]       abre la ventana de verdad y mide cuánto gasta en dibujar, con señal y sin ella
namespace views
{
using namespace juce;

struct Bench
{
    File library = [] { auto f = File::createTempFile ("gsc_vistas"); f.createDirectory(); return f; }();
    gsc::Look look; gsc::Engine engine; gsc::Rig rig; AudioDeviceManager none;
    gsc::FittedView frame; gsc::MainView& view;
    Bench() : rig (engine, library, nullptr), frame (rig, &none), view (frame.view) { start(); }
    ~Bench() { LookAndFeel::setDefaultLookAndFeel (nullptr); library.deleteRecursively(); }

    void start() { LookAndFeel::setDefaultLookAndFeel (&look); engine.prepare (48000, 128); engine.inputEnabled = true; }
    void preset (const char* name) { for (int i = 0; i < (int) rig.presets().size(); ++i) if (rig.presets()[(size_t) i].name == gsc::u8 (name)) rig.loadPreset (i); MessageManager::getInstance()->runDispatchLoopUntil (300); }
    void pick (const char* type) { for (auto& s : rig.slots()) if (std::strcmp (s.type->id, type) == 0) { view.selectForTest ({ gsc::Selection::Kind::block, s.uid }); return; } }
    // Notas pulsadas cada medio segundo: los vúmetros y el cable se mueven como al tocar.
    void play (int blocks)
    {
        std::array<float, 128> x {}, l {}, r {};
        for (int b = 0; b < blocks; ++b)
        {
            for (auto& a : x) { a = loud ? (float) (0.30 * std::exp (-3.0 * std::fmod (time, 0.5)) * std::sin (MathConstants<double>::twoPi * 110.0 * time)) : 0.0f; time += 1.0 / 48000; }
            const float* in[] { x.data() }; float* out[] { l.data(), r.data() }; engine.process (in, 1, out, 2, 128);
        }
    }
    double time = 0; std::atomic<bool> loud { true };
};

struct Format { const char* name; int width, height; float scale; };
// El área útil de una ventana maximizada, sin la barra de tareas ni la de título.
static constexpr Format formats[] { { "portatil", 1536, 880, 1.25f }, { "monitor", 1920, 1000, 1.0f }, { "chica", 900, 560, 1.0f }, { "grande", 2560, 1368, 1.0f }, { "ultraancha", 3440, 1368, 1.0f }, { "vertical", 1080, 1800, 1.0f } };

inline int draw (const File& dir, const String& only)
{
    using Page = gsc::MainView::Page; dir.createDirectory(); Bench b; int written = 0;
    for (const auto& f : formats)
    {
        if (only.isNotEmpty() && only != f.name) continue; b.frame.setSize (f.width, f.height);
        const auto shot = [&] (const char* name)
        {
            b.play (200); for (int i = 0; i < 12; ++i) { b.play (11); b.view.tick(); } MessageManager::getInstance()->runDispatchLoopUntil (20);
            const auto img = b.frame.createComponentSnapshot (b.frame.getLocalBounds(), true, f.scale); const auto file = dir.getChildFile (String (f.name) + "-" + name + ".png"); file.deleteFile(); FileOutputStream s (file); if (s.openedOk() && PNGImageFormat().writeImageToStream (img, s)) ++written;
        };
        b.preset ("Ambiente de alabanza"); b.view.selectForTest ({}); b.rig.setFootMode (gsc::FootMode::scenes); b.view.setPage (Page::rig); shot ("1-principal");
        b.rig.setFootMode (gsc::FootMode::pedals); shot ("2-pedales"); b.pick ("delay"); shot ("3-panel"); b.view.selectForTest ({}); b.view.setLibrary (true); shot ("4-biblioteca"); b.view.setLibrary (false, 0);
        b.view.setPage (Page::stage); shot ("5-en-vivo"); b.rig.setFootMode (gsc::FootMode::presets); shot ("6-en-vivo-presets"); b.view.setPage (Page::tuner); shot ("7-afinador"); b.view.setPage (Page::audio); shot ("8-audio"); b.view.setPage (Page::rig);
        b.preset ("Ritmo moderno"); b.pick ("eq"); shot ("9-ecualizador"); b.engine.inputEnabled = false; b.preset ("Dos amplis en estéreo"); b.view.selectForTest ({}); shot ("10-caminos"); b.engine.inputEnabled = true;
        b.preset ("Metal en V"); b.pick ("amp"); shot ("12-ampli"); b.pick ("eq5"); shot ("13-grafico"); b.view.selectForTest ({}); b.view.setLibrary (true, 3); shot ("14-bloques"); b.view.setLibrary (false, 0); b.preset ("Bajo de estadio"); b.pick ("cabina"); shot ("15-cabina");
    }
    if (only.isEmpty() || only == "aparatos")
    {   // Todos los aparatos del catálogo, para ver de un vistazo que cada uno se distingue y lleva su marca y modelo.
        constexpr int cell = 176, high = 214, across = 11; int n = 0; for (auto& t : gsc::blockTypes()) if (t.role == gsc::Role::normal) n += (int) std::max<size_t> (1, t.models.size());
        Image img (Image::RGB, cell * across, high * ((n + across - 1) / across), true); int k = 0;
        {
        Graphics g (img); g.fillAll (gsc::colours::canvas);
        for (auto& t : gsc::blockTypes()) if (t.role == gsc::Role::normal) for (int i = 0; i < (int) std::max<size_t> (1, t.models.size()); ++i, ++k)
        {
            gsc::Slot s; s.type = &t; s.block = t.create (t); if (const int m = t.modelParam(); m >= 0) s.block->param[(size_t) m] = (float) i; s.block->on = k % 7 != 6; s.block->prepare (48000, 128); constexpr float h = 150; const float w = gsc::DeviceArt::width (t, h);
            const auto r = juce::Rectangle<float> ((float) (cell * (k % across)), (float) (high * (k / across)), cell, high); gsc::DeviceArt::draw (g, juce::Rectangle<float> (w, h).withCentre ({ r.getCentreX(), r.getY() + 12 + h * 0.5f }), s, false);
            g.setColour (Colours::white); g.setFont (gsc::text (11.5f)); g.drawFittedText (gsc::inspiration (*s.block), r.withTop (r.getBottom() - 42).toNearestInt().reduced (6, 0), Justification::centred, 2, 0.8f);
        }
        }
        const auto file = dir.getChildFile ("aparatos.png"); file.deleteFile(); FileOutputStream o (file); if (o.openedOk() && PNGImageFormat().writeImageToStream (img, o)) ++written;
    }
    if (only.isEmpty() || only == "menus")
    {   // Un menú y un diálogo, dibujados con las mismas funciones que usan las ventanas de verdad.
        AlertWindow box ("Cambios sin guardar", gsc::u8 ("El preset «Ambiente de alabanza» tiene cambios. Si sales ahora se pierden."), MessageBoxIconType::QuestionIcon); box.addTextEditor ("nombre", "Ambiente de alabanza", "Nombre"); box.addButton ("Volver", 0, KeyPress (KeyPress::returnKey)); box.addButton ("Salir sin guardar", 1);
        Image img (Image::RGB, 1200, 520, true); { Graphics g (img); g.fillAll (gsc::colours::canvas); g.addTransform (AffineTransform::scale (1.25f)); g.saveState(); g.setOrigin (20, 20); b.look.drawPopupMenuBackground (g, 300, 330); int y = 8;
        const auto item = [&] (const char* text, bool active, bool over, bool ticked, bool sub, const char* key = "") { b.look.drawPopupMenuItem (g, { 6, y, 288, 32 }, false, active, over, ticked, sub, gsc::u8 (text), key, nullptr, nullptr); y += 32; };
        b.look.drawPopupMenuSectionHeader (g, { 6, y, 288, 30 }, "Pulsador 2"); y += 30; item ("Compresor  (1)", true, false, false, false); item ("Overdrive", true, false, true, false); item ("Delay  (3)", true, true, false, false); item ("Camino B", false, false, false, false); b.look.drawPopupMenuItem (g, { 6, y, 288, 10 }, true, true, false, false, false, {}, {}, nullptr, nullptr); y += 10; item ("Buscar en el equipo…", true, false, false, true); item ("Ninguno", true, false, false, false, "Supr"); g.restoreState();
        g.drawImageAt (box.createComponentSnapshot (box.getLocalBounds(), true, 1.0f), 350, 40); } const auto file = dir.getChildFile ("11-menus.png"); file.deleteFile(); FileOutputStream s (file); if (s.openedOk() && PNGImageFormat().writeImageToStream (img, s)) ++written;
    }
    std::printf ("%d vistas en %s\n", written, dir.getFullPathName().toRawUTF8()); return written > 0 ? 0 : 1;
}

inline double seconds (HANDLE h, bool process)
{
    FILETIME a, b, kernel, user; if (process) GetProcessTimes (h, &a, &b, &kernel, &user); else GetThreadTimes (h, &a, &b, &kernel, &user);
    const auto t = [] (FILETIME f) { return (double) (((uint64) f.dwHighDateTime << 32) | f.dwLowDateTime) * 1.0e-7; }; return t (kernel) + t (user);
}
// El motor corre en su propio hilo, al ritmo real, y su tiempo se descuenta: queda lo que cuesta la ventana.
inline int load (double length)
{
    Bench b; b.preset ("Ambiente de alabanza"); b.view.selectForTest ({}); std::atomic<bool> run { true }; std::atomic<HANDLE> audio { nullptr };
    std::thread feeder ([&] { HANDLE self = nullptr; DuplicateHandle (GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &self, 0, FALSE, DUPLICATE_SAME_ACCESS); audio = self; auto next = std::chrono::steady_clock::now(); while (run) { b.play (4); next += std::chrono::microseconds (10667); std::this_thread::sleep_until (next); } });
    while (audio.load() == nullptr) Thread::sleep (1);
    const auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.withTrimmedTop (31); b.frame.setBounds (area); b.frame.setAlwaysOnTop (true); b.frame.addToDesktop (ComponentPeer::windowIsTemporary); b.frame.setVisible (true);
    const auto measure = [&] (const char* what)
    {
        auto* mm = MessageManager::getInstance(); mm->runDispatchLoopUntil (1500); const auto cost = [&] { return seconds (GetCurrentProcess(), true) - seconds (audio.load(), false); };
        const double c0 = cost(), t0 = Time::getMillisecondCounterHiRes(); mm->runDispatchLoopUntil ((int) (length * 1000)); const double spent = cost() - c0, wall = (Time::getMillisecondCounterHiRes() - t0) * 0.001;
        std::printf ("%-28s %5.1f %% de un nucleo\n", what, 100 * spent / wall); std::fflush (stdout);
    };
    std::printf ("ventana de %d x %d\n", area.getWidth(), area.getHeight()); measure ("principal, tocando"); b.view.setPage (gsc::MainView::Page::stage); measure ("en vivo, tocando"); b.view.setPage (gsc::MainView::Page::rig); b.loud = false; measure ("principal, en silencio");
    b.frame.removeFromDesktop(); run = false; feeder.join(); return 0;
}
} // namespace views
