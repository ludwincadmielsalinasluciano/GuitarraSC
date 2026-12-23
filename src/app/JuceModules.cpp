// Los módulos de JUCE se compilan en esta biblioteca estática y los comparten la app, el plugin y las pruebas.
#if defined (__MINGW32__)
// IID_PPV_ARGS de LLVM-MinGW usa el tipo del puntero inteligente en dos llamadas Direct2D de JUCE.
#include <windows.h>
#include <dxgi.h>
namespace juce { template <class Type> class ComSmartPtr; }
template <> const GUID& __mingw_uuidof<juce::ComSmartPtr<IDXGISurface>>() { return IID_IDXGISurface; }
template <> const GUID& __mingw_uuidof<juce::ComSmartPtr<IDXGIDevice>>()  { return IID_IDXGIDevice; }
#endif
