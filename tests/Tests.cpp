#include "BlockTests.h"
#include "DspTests.h"
#include "EngineTests.h"
#include "Measure.h"
#include "NamTests.h"
#include "PresetTests.h"
#include "RouteTests.h"
#include "ViewTools.h"
#include <cstdlib>
#include <new>

void* operator new (std::size_t n) { alloc::note(); if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { alloc::note(); std::free (p); }
void operator delete (void* p, std::size_t) noexcept { alloc::note(); std::free (p); }
#if defined (GSC_WRAP_MALLOC)
extern "C"
{
    void* __real_malloc (size_t); void* __real_realloc (void*, size_t); void* __real_calloc (size_t, size_t); void* __real__aligned_malloc (size_t, size_t);
    void* __wrap_malloc (size_t n) { alloc::note(); return __real_malloc (n); }
    void* __wrap_realloc (void* p, size_t n) { alloc::note(); return __real_realloc (p, n); }
    void* __wrap_calloc (size_t a, size_t b) { alloc::note(); return __real_calloc (a, b); }
    void* __wrap__aligned_malloc (size_t n, size_t a) { alloc::note(); return __real__aligned_malloc (n, a); }
}
#endif

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juceReady;
    const std::string group = argc > 1 ? argv[1] : "todo";
    if (group == "medir") { measure(); return 0; }
    if (group == "catalogo" && argc > 2) return catalogue (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])));
    if (group == "pasar") return passThrough (argc, argv);
    if (group == "vistas") return views::draw (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? juce::String::fromUTF8 (argv[2]) : juce::String ("vistas")), argc > 3 ? argv[3] : "");
    if (group == "cpu") return views::load (argc > 2 ? std::atof (argv[2]) : 8.0);
    const std::vector<std::pair<std::string, void (*)()>> groups { { "dsp", dspTests }, { "bloques", blockTests }, { "nam", namTests }, { "motor", engineTests }, { "presets", presetTests }, { "caminos", pathTests }, { "nuevos", newBlockTests }, { "pedalera", boardTests } };
    for (auto& [name, fn] : groups)
        if (group == "todo" || group == name) { std::printf ("%s\n", name.c_str()); std::fflush (stdout); fn(); }
    std::printf ("%d comprobaciones, %d fallos\n", kit::checks, kit::failures);
    return kit::failures == 0 ? 0 : 1;
}
