#pragma once
// mat.rack: cadena de voz completa, controlada con macros.
// Compresor, EQ, nivelador, de-esser, saturacion y slap en paralelo, en ese orden.
#include "Core.h"

struct RackCore
{
    enum { comp, bright, hipass, deess, drive, low, slap, output };
    static constexpr mat::Theme theme { 0xff8c9eff, 0xff0b1033, 0xffe2e6ff };
    static constexpr double tailSeconds = 1;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Curva de la cadena. Se angosta al comprimir";
    static constexpr mat::Param params[] = {
        { "comp",   "Compressor", mat::Unit::percent, 0, 100, 40, "Dos compresores a la vez: uno controla y otro nivela" },
        { "bright", "Brighten",   mat::Unit::percent, 0, 100, 25, "Presencia y aire" },
        { "hipass", "Hi Pass",    mat::Unit::hz,      20, 400, 95,"Corta graves" },
        { "deess",  "DeEss",      mat::Unit::percent, 0, 100, 50, "Doma las eses después del brillo" },
        { "drive",  "Drive",      mat::Unit::percent, 0, 100, 20, "Saturación" },
        { "low",    "Low Vocal",  mat::Unit::percent, 0, 100, 20, "Peso para tus graves" },
        { "slap",   "Slap",       mat::Unit::percent, 0, 100, 15, "Eco corto en paralelo" },
        { "output", "Output",     mat::Unit::db,      -12, 12, 0, "Volumen de salida" } };
    static constexpr mat::Preset presets[] = {
        { "Como la captura", { 25, 5, 150, 65, 15, 0, 25, 0 } },
        { "Verso grave",     { 40, 20, 80, 45, 25, 50, 8, 0 } },
        { "Coro F4–A4",      { 55, 45, 110, 60, 20, 10, 18, 0 } },
        { "Ad-libs sucios",  { 75, 50, 220, 55, 65, 0, 45, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "60 Hz" }, { 0.21f, "200" }, { 0.493f, "1 kHz" }, { 0.736f, "4" }, { 0.897f, "10" }, { 1, "18 kHz" } };
    static constexpr double presDb = 4, airDb = 8, lowDb = 6;

    float meters[mat::numMeters] {}; // compresion, eses

    void prepare (double newSr)
    {
        sr = newSr; first.prepare (sr); level.prepare (sr); tamer.prepare (sr);
        for (int c = 0; c < 2; ++c) { auto& k = ch[c]; k.hp.f.reset(); k.low.f.reset(); k.pres.f.reset(); k.air.z = k.thin.z = k.dark.z = 0; k.pres.set (3600, 0.8, sr); k.low.set (150, 0.8, sr); k.air.set (9000, sr); k.thin.set (300, sr); k.dark.set (5000, sr); k.shape.prepare (sr); k.echo.prepare (0.25, sr); }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        const double a = p[comp] * 0.01, b = p[bright] * 0.01, dr = p[drive] * 0.01 * 0.7, sl = p[slap] * 0.01 * 0.6, out = mat::fromDb (p[output]);
        first.set (-8 - 28 * a, 1 + 2.5 * std::min (1.0, a * 2), 8, 0.012, 0.12);
        const double makeup = mat::fromDb (0.75 * first.curve (-13));
        level.set (a * 0.45);
        const double gp = mat::fromDb (presDb * b), ga = mat::fromDb (airDb * b), gl = mat::fromDb (lowDb * p[low] * 0.01);
        for (auto& k : ch) k.hp.set (p[hipass], sr);
        float* d[2] = { l, r };

        for (int i = 0; i < n; ++i)
        {
            const double g = first.run (std::max (std::abs (l[i]), std::abs (r[i]))) * makeup;
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                d[c][i] = (float) k.air.highShelf (k.pres.run (k.low.run (k.hp.run (d[c][i] * g), gl), gp), ga);
            }
            const double g2 = level.run (std::max (std::abs (l[i]), std::abs (r[i])));
            l[i] = (float) (l[i] * g2); r[i] = (float) (r[i] * g2);
        }
        mat::TamerParams t; t.tame = p[deess] * 0.01; t.focusHz = 6600; t.airKeep = 0.7;
        tamer.setParams (t);
        meters[1] = (float) tamer.process (d, 2, n);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                auto& k = ch[c];
                const double y = k.shape.run (d[c][i], dr), e = k.echo.read ((c == 0 ? 0.108 : 0.121) * sr);
                k.echo.push (k.dark.low (k.thin.high (y)) + 0.15 * e);
                d[c][i] = (float) mat::softCeil (out * (y + sl * e));
            }
        meters[0] = (float) (first.gr + level.comp.gr);
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double f = mat::barFreq (i), w = std::pow (p[hipass] / f, 4), k = p[bright] * 0.01;
            const double dB = mat::bellDb (f, 150, 0.8, lowDb * p[low] * 0.01) + mat::bellDb (f, 3600, 0.8, presDb * k) + mat::highShelfDb (f, 9000, airDb * k);
            const double ess = mat::BrightnessTamer::responseDb (f, 6600, 0.7, std::max (0.0f, m[1]));
            b[i] = mat::curveBar (dB, 0.016 * std::max (0.0f, m[0]) - 0.035 * (ess - 15 * std::log10 (1 + w)));
        }
    }

private:
    struct Channel { mat::HighPass hp; mat::Bell low, pres; mat::Pole air, thin, dark; mat::Shaper shape; mat::Delay echo; };
    Channel ch[2]; mat::Comp first; mat::Leveler level; mat::BrightnessTamer tamer; double sr = 48000;
};
