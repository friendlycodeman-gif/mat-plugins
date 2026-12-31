#pragma once
// mat.fet: compresor tipo FET con color. Va antes del EQ.
#include "Core.h"

struct FetCore
{
    enum { input, squeeze, attack, release, color, tone, mix, output, ratio, detect };
    static constexpr mat::Theme theme { 0xff5aa9ff, 0xff04142b, 0xffd6e9ff };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Arriba: nivel de entrada. Abajo: compresión";
    static constexpr mat::Param params[] = {
        { "input",   "Input",   mat::Unit::db,      -12, 24, 0,     "Lleva el promedio de tu voz a la zona marcada, cerca de -18 dB" },
        { "squeeze", "Squeeze", mat::Unit::percent, 0, 100, 45,     "Cuánto aprieta" },
        { "attack",  "Attack",  mat::Unit::ms,      0.2f, 20, 3,    "Más lento deja pasar el golpe de cada sílaba" },
        { "release", "Release", mat::Unit::ms,      40, 400, 90,    "Más corto suena más agresivo y al frente" },
        { "color",   "Color",   mat::Unit::percent, 0, 100, 30,     "Saturación tipo FET" },
        { "tone",    "Tone",    mat::Unit::bipolar, -100, 100, 0,   "Izquierda más oscuro, derecha más brillante" },
        { "mix",     "Mix",     mat::Unit::percent, 0, 100, 100,    "Mezcla con la voz sin comprimir" },
        { "output",  "Output",  mat::Unit::db,      -12, 12, 0,     "Volumen de salida" },
        { "ratio",   "Ratio",   mat::Unit::choice,  0, 4, 0,        "4:1 controla, 20:1 limita, All exagera y ensucia", "4:1|8:1|12:1|20:1|All" },
        { "detect",  "Detector", mat::Unit::hz,     20, 400, 90,    "Ignora graves al medir, para que la proximidad no haga bombear" } };
    static constexpr mat::Preset presets[] = {
        { "Como la captura",  { 0, 50, 0.4f, 110, 30, 0, 100, 0, 0, 20 } },
        { "Verso grave",      { 0, 40, 5, 110, 35, -10, 100, 0, 0, 110 } },
        { "Coro F4–A4",       { 0, 50, 3, 80, 30, 10, 100, 0, 0, 90 } },
        { "Ad-libs al frente",{ 0, 65, 1, 60, 45, 15, 100, 0, 1, 120 } },
        { "Paralelo con mugre",{ 3, 85, 0.5f, 50, 80, 0, 40, 0, 1, 90 } },
        { "All en paralelo",  { 0, 80, 1, 60, 60, 0, 35, 0, 4, 120 } } };
    static constexpr mat::Tick ticks[] = { { 0, "-48 dB" }, { 0.25f, "-36" }, { 0.5f, "-24" }, { 0.625f, "-18" }, { 0.75f, "-12" }, { 1, "0" } };

    float meters[mat::numMeters] { -90, 0, 0, 0 }; // nivel RMS de entrada, reduccion

    void prepare (double newSr)
    {
        sr = newSr;
        comp.prepare (sr);
        rms = 0; rmsC = mat::timeCoef (0.3, sr);
        for (auto& c : ch) { c.side.f.reset(); c.shape.prepare (sr); c.lo.set (300, sr); c.hi.set (3000, sr); c.lo.z = c.hi.z = 0; }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        static constexpr double ratios[] = { 4, 8, 12, 20, 14 }, knees[] = { 6, 3, 2, 1, 0.5 };
        const int mode = (int) p[ratio]; const bool all = mode == 4;
        const double thr = -0.42 * p[squeeze] - (all ? 4 : 0);
        for (auto& c : ch) c.side.set (p[detect], sr);
        comp.set (thr, ratios[mode], knees[mode], p[attack] * 0.001, p[release] * 0.001);
        // Compensa el volumen para que Squeeze se juzgue por el sonido y no por nivel.
        const double makeup = mat::fromDb (0.7 * comp.curve (-10));
        const double in = mat::fromDb (p[input]), out = mat::fromDb (p[output]), col = std::min (1.0, p[color] * 0.01 + (all ? 0.3 : 0.0)), wet = p[mix] * 0.01;
        const double gl = mat::fromDb (-3.5 * p[tone] * 0.01), gh = mat::fromDb (3.5 * p[tone] * 0.01);

        for (int i = 0; i < n; ++i)
        {
            const double x[2] = { l[i] * in, r[i] * in };
            rms = 0.5 * (x[0] * x[0] + x[1] * x[1]) + rmsC * (rms - 0.5 * (x[0] * x[0] + x[1] * x[1]));
            const double level = std::max (std::abs (ch[0].side.run (x[0])), std::abs (ch[1].side.run (x[1])));
            const double g = comp.run (level) * makeup;
            float* d[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                double y = ch[c].shape.run (x[c] * g, col * 0.6);
                y = ch[c].hi.highShelf (ch[c].lo.lowShelf (y, gl), gh);
                d[c][i] = (float) (out * mat::lerp (x[c], y, wet));
            }
        }
        meters[0] = (float) (10 * std::log10 (rms + 1e-10));
        meters[1] = (float) comp.gr;
    }

    static void bars (const float*, const float* m, mat::Bar* b)
    {
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double t = (i + 0.5) / mat::numBars, dB = -48 + 48 * t;
            const bool sweet = dB > -21 && dB < -15;
            const double up = dB < m[0] ? 0.46 : (sweet ? 0.16 : 0.05);
            const double down = t * 20 < m[1] ? 0.46 : 0.05;
            b[i] = { (float) (0.5 - up), (float) (0.5 + down), sweet ? 1.0f : 0.0f };
        }
    }

private:
    struct Channel { mat::HighPass side; mat::Shaper shape; mat::OnePole lo, hi; };
    Channel ch[2]; mat::Comp comp; double sr = 48000, rms = 0, rmsC = 0;
};
