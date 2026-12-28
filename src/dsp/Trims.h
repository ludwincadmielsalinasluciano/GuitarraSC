#pragma once
// Ajuste de volumen de cada modelo, en dB, para que cambiar de uno a otro no cambie el volumen. Lo escribe tests/igualar.py.
namespace gsc::trims
{
constexpr float overdrive[] { -0.6f, -5.3f, -7.1f, -11.2f, -3.0f, -8.7f, -6.7f, -6.3f, -1.4f, -6.8f };
constexpr float distorsion[] { -2.4f, -0.2f, -13.3f, -3.4f, -12.1f, 1.0f, -13.1f, -11.3f };
constexpr float fuzz[] { 2.6f, -3.6f, -3.4f, -5.2f, -2.9f, -4.3f, 1.5f, 1.5f };
constexpr float amp[] { 6.7f, -4.5f, -8.0f, -9.0f, 0.1f, -1.7f, 19.8f, -5.1f, 0.9f, -6.3f, -4.7f, -5.3f, -9.0f, -10.1f, -8.6f, -7.9f, -7.7f, -9.9f, -10.0f, 3.8f };
constexpr float cabina[] { -2.5f, -2.0f, -1.8f, -2.7f, -2.4f, -2.3f, -2.5f, -2.2f, -2.2f, -2.0f, -1.5f, -1.9f };
constexpr float micro[] { 0.0f, 1.9f, 0.9f, 1.6f, 1.5f, 1.0f };
constexpr float reverb[] { -0.7f, 2.1f, 1.2f, 4.9f, -8.0f, 0.6f, 7.8f, -2.1f };
} // namespace gsc::trims
