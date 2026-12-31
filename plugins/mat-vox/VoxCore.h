#pragma once
// mat.vox: nivelador en serie, curva sonrisa y drive sutil, con guardia de eses.
#include "Core.h"

struct VoxCore
{
    enum { lift, smile, drive, guard, mix, output };
    static constexpr mat::Theme theme { 0xffff7ab8, 0xff2b0418, 0xffffe0ee };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Curva sonrisa. Se angosta al comprimir";
    static constexpr mat::Param params[] = {
        { "lift",   "Lift",    mat::Unit::percent, 0, 100, 45,  "Empareja y trae la voz al frente" },
        { "smile",  "Smile",   mat::Unit::percent, 0, 100, 35,  "Cuerpo y brillo a la vez, con menos caja" },
        { "drive",  "Drive",   mat::Unit::percent, 0, 100, 20,  "Saturación sutil" },
        { "guard",  "S Guard", mat::Unit::percent, 0, 100, 45,  "Evita que el brillo rompa las eses" },
        { "mix",    "Mix",     mat::Unit::percent, 0, 100, 100, "Mezcla con la voz original" },
        { "output", "Output",  mat::Unit::db,      -12, 12, 0,  "Volumen de salida" } };
    static constexpr mat::Preset presets[] = {
        { "Verso grave", { 40, 25, 25, 40, 100, 0 } },
        { "Coro F4–A4",  { 55, 45, 20, 55, 100, 0 } },
        { "Ad-libs",     { 70, 55, 35, 60, 100, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "60 Hz" }, { 0.21f, "200" }, { 0.493f, "1 kHz" }, { 0.736f, "4" }, { 0.897f, "10" }, { 1, "18 kHz" } };

    float meters[mat::numMeters] {}; // reduccion total, reduccion de eses

    void prepare (double newSr)
    {
        sr = newSr; first.prepare (sr); second.prepare (sr); tamer.prepare (sr);
        env = 0; envA = mat::timeCoef (0.008, sr); envR = mat::timeCoef (0.06, sr);
        for (auto& c : ch) { c.shape.prepare (sr); c.lo.set (180, sr); c.hi.set (7500, sr); c.lo.z = c.hi.z = 0; c.box.set (420, 0.9, sr); c.pres.set (3500, 0.8, sr); c.box.f.reset(); c.pres.f.reset(); }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        const double a = p[lift] * 0.01, s = p[smile] * 0.01;
        // Dos compresores haciendo poco: uno lento que nivela y uno rapido que afirma.
        first.set (-10 - 24 * a, 1 + 1.8 * a, 12, 0.012, 0.18);
        second.set (-10 - 20 * a, 1 + 2.5 * a, 8, 0.003, 0.07);
        const double c1 = first.curve (-15), c2 = second.curve (-9 - c1);
        const double makeup = mat::fromDb ((c1 + c2) * 0.9), out = mat::fromDb (p[output] - 1.2 * s);
        const double gLo = mat::fromDb (lowDb * s), gBox = mat::fromDb (boxDb * s), gPres = mat::fromDb (presDb * s), gHi = mat::fromDb (airDb * s);
        const double dr = p[drive] * 0.01 * 0.6, wet = p[mix] * 0.01;

        float dryL[mat::chunk], dryR[mat::chunk];
        std::copy (l, l + n, dryL); std::copy (r, r + n, dryR);
        float* d[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double x[2] = { l[i], r[i] };
            const double pw = std::max (x[0] * x[0], x[1] * x[1]);
            env = pw + (pw > env ? envA : envR) * (env - pw);
            const double g1 = first.run (std::sqrt (env));
            const double g = g1 * second.run (std::max (std::abs (x[0]), std::abs (x[1])) * g1) * makeup;
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                double y = k.shape.run (x[c] * g, dr);
                y = k.pres.run (k.box.run (k.lo.lowShelf (y, gLo), gBox), gPres);
                d[c][i] = (float) k.hi.highShelf (y, gHi);
            }
        }
        mat::TamerParams t; t.tame = p[guard] * 0.01; t.focusHz = 6800; t.airKeep = 0.7;
        tamer.setParams (t);
        const double ess = tamer.process (d, 2, n);
        for (int i = 0; i < n; ++i)
        {
            l[i] = (float) mat::lerp (dryL[i], mat::softCeil (l[i] * out), wet);
            r[i] = (float) mat::lerp (dryR[i], mat::softCeil (r[i] * out), wet);
        }
        meters[0] = (float) (first.gr + second.gr);
        meters[1] = (float) ess;
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        const double s = p[smile] * 0.01;
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double f = mat::barFreq (i);
            const double dB = mat::lowShelfDb (f, 180, lowDb * s) + mat::bellDb (f, 420, 0.9, boxDb * s) + mat::bellDb (f, 3500, 0.8, presDb * s) + mat::highShelfDb (f, 7500, airDb * s);
            const double ess = mat::BrightnessTamer::responseDb (f, 6800, 0.7, std::max (0.0f, m[1]));
            b[i] = mat::curveBar (dB, 0.018 * std::max (0.0f, m[0]) - 0.035 * ess);
        }
    }

private:
    static constexpr double lowDb = 4, boxDb = -3, presDb = 2, airDb = 7;
    struct Channel { mat::Shaper shape; mat::OnePole lo, hi; mat::Bell box, pres; };
    Channel ch[2]; mat::Comp first, second; mat::BrightnessTamer tamer;
    double sr = 48000, env = 0, envA = 0, envR = 0;
};
