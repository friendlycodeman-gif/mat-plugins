#pragma once
// Contrato comun de los plugins mat.*: cada uno define un "Core" en C++ puro.
// El mismo Core se compila dentro del VST3 (JUCE) y de la maqueta web (WASM).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "BrightnessTamer.h"
#include "Dsp.h"

namespace mat
{
enum class Unit { percent, bipolar, db, hz, ms, sec, choice };

struct Param  { const char* id; const char* name; Unit unit; float min, max, def; const char* help; const char* choices = ""; };
struct Preset { const char* name; float values[16]; };
struct Tick   { float pos; const char* text; };
struct Theme  { uint32_t chassis, night, pale; };
struct Bar    { float lo, hi, weight; };              // 0 = arriba, 1 = abajo
struct Transport { double bpm = 120, ppq = 0; };

constexpr int numBars = 64, numMeters = 16, chunk = 32;

template <typename T, size_t N> constexpr int count (const T (&)[N]) { return (int) N; }

inline Bar around (double half, double weight)
{
    half = clamp (half, 0.03, 1.0) * 0.5;
    return { (float) (0.5 - half), (float) (0.5 + half), (float) clamp (weight, 0.0, 1.0) };
}

// Eje de frecuencia de las pantallas: 60 Hz a 18 kHz.
inline double barFreq (int i) { return 60.0 * std::pow (300.0, (i + 0.5) / numBars); }
inline Bar curveBar (double dB, double pinch = 0) { return around (0.58 + dB * 0.05 - pinch, std::abs (dB) / 5.0); }

// Suaviza las perillas, trabaja siempre en estereo y lleva el reloj musical.
template <class Core>
class Engine
{
public:
    static constexpr int numParams = count (Core::params);

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        k = 1.0f - (float) std::exp (-chunk / (0.02 * sr));
        for (int i = 0; i < numParams; ++i) now[i] = target[i];
        core.prepare (sr);
    }

    void setParam (int i, float v) { target[i] = v; }

    void process (float* l, float* r, int n, Transport t)
    {
        for (int at = 0; at < n; at += chunk)
        {
            const int size = std::min (chunk, n - at);
            for (int i = 0; i < numParams; ++i)
            {
                if (Core::params[i].unit == Unit::choice) now[i] = target[i];
                else now[i] += k * (target[i] - now[i]);
                if (std::abs (now[i] - target[i]) < 1.0e-4f) now[i] = target[i];
            }
            core.process (l + at, r + at, size, now, t);
            t.ppq += size * t.bpm / (60.0 * sr);
        }
    }

    Core core;

private:
    double sr = 48000;
    float k = 1, now[numParams] {}, target[numParams] {};
};
} // namespace mat
