#pragma once
// mat.space: envio todo en uno. Filtros, chorus/flanger con pitch, delay corto y reverb.
#include "Core.h"

struct SpaceCore
{
    enum { reverb, decay, delay, time, swirl, lowcut, highcut, mix, mode };
    static constexpr mat::Theme theme { 0xffa38bff, 0xff120833, 0xffe6dfff };
    static constexpr double tailSeconds = 5;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Cola en el tiempo. En color, los ecos";
    static constexpr mat::Param params[] = {
        { "reverb",  "Reverb",   mat::Unit::percent, 0, 100, 70,        "Nivel de la reverb" },
        { "decay",   "Decay",    mat::Unit::sec,     0.3f, 6, 1.8f,     "Largo de la cola" },
        { "delay",   "Delay",    mat::Unit::percent, 0, 100, 25,        "Nivel del delay corto" },
        { "time",    "Time",     mat::Unit::ms,      40, 250, 110,      "Tiempo del delay corto" },
        { "swirl",   "Swirl",    mat::Unit::percent, 0, 100, 20,        "Chorus y flanger con leve variación de pitch" },
        { "lowcut",  "Low Cut",  mat::Unit::hz,      80, 800, 280,      "Saca graves antes del efecto" },
        { "highcut", "High Cut", mat::Unit::hz,      2500, 18000, 12000,"Oscurece el efecto" },
        { "mix",     "Mix",      mat::Unit::percent, 0, 100, 100,       "100 % si va en un envío" },
        { "mode",    "Modo",     mat::Unit::choice,  0, 1, 0,           "Carácter de la reverb", "Brillante|Plate" } };
    static constexpr mat::Preset presets[] = {
        { "Voz principal brillante", { 70, 1.8f, 20, 110, 15, 280, 13000, 100, 0 } },
        { "Plate atrás",             { 80, 2.6f, 0, 110, 10, 320, 7500, 100, 1 } },
        { "Cola corta",              { 35, 0.8f, 45, 90, 10, 300, 9000, 100, 0 } },
        { "Nocturno con pitch",      { 60, 3.2f, 30, 180, 65, 350, 8500, 100, 1 } } };
    static constexpr mat::Tick ticks[] = { { 0, "0 s" }, { 0.333f, "1" }, { 0.667f, "2" }, { 1, "3 s" } };

    float meters[mat::numMeters] {}; // nivel del efecto

    void prepare (double newSr)
    {
        sr = newSr; verb.prepare (sr);
        level = 0; timeNow = 0;
        for (int c = 0; c < 2; ++c) { auto& k = ch[c]; k.hp.f.reset(); k.lp.f.reset(); k.mod.prepare (0.03, sr); k.echo.prepare (0.3, sr); k.pre.prepare (0.05, sr); k.damp.z = 0; k.damp.set (5000, sr); k.a.p = 0.25 * c; k.b.p = 0.5 * c; }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        const bool plate = p[mode] > 0.5f;
        verb.set (plate ? mat::Reverb::Voicing { 0.62, 6500, 0.72, 0.25 } : mat::Reverb::Voicing { 1.1, 13500, 0.55, 0.35 }, p[decay]);
        const double pre = (plate ? 0.002 : 0.018) * sr, sw = p[swirl] * 0.01, wet = p[mix] * 0.01;
        const double target = p[time] * 0.001 * sr;
        if (timeNow == 0) timeNow = target;
        for (auto& k : ch) { k.hp.set (p[lowcut], sr); k.lp.set (p[highcut], sr); }

        for (int i = 0; i < n; ++i)
        {
            timeNow += 0.0004 * (target - timeNow);
            const double x[2] = { l[i], r[i] };
            double send[2], echo[2], out[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                const double y = k.lp.run (k.hp.run (x[c]));
                // Dos copias que se mueven a distinto ritmo: hasta unos 12 centésimos de tono.
                const double chorus = k.mod.read ((0.012 + 0.0032 * k.a.run (0.35, sr)) * sr);
                const double flange = k.mod.read ((0.0030 + 0.0018 * k.b.run (0.21, sr)) * sr);
                k.mod.push (y + 0.35 * sw * flange);
                send[c] = y * (1 - 0.35 * sw) + sw * (0.8 * chorus + 0.45 * flange);
            }
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                echo[c] = k.echo.read (timeNow * (c == 0 ? 1.0 : 1.12));
                k.echo.push (send[c] + 0.3 * k.damp.low (echo[c]));
                k.pre.push (send[c] + 0.4 * p[delay] * 0.01 * echo[c]);
            }
            verb.run (ch[0].pre.read (pre), ch[1].pre.read (pre), out[0], out[1]);
            const double rv = p[reverb] * 0.01 * (plate ? 0.42 : 0.5), dl = p[delay] * 0.01 * 0.7;
            for (int c = 0; c < 2; ++c)
            {
                const double e = rv * out[c] + dl * echo[c] + 0.55 * sw * send[c];
                level = std::max (std::abs (e), level * (1 - 3 / sr));
                (c == 0 ? l : r)[i] = (float) mat::lerp (x[c], e, wet);
            }
        }
        meters[0] = (float) level;
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        const double glow = 0.75 + 0.25 * mat::clamp (m[0] * 3, 0, 1);
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double t = 3.0 * i / mat::numBars, step = 3.0 / mat::numBars;
            double h = p[reverb] * 0.0085 * std::pow (10.0, -2.0 * t / p[decay]), w = 0;
            for (int k = 1; k < 8; ++k)
            {
                const double at = k * p[time] * 0.001;
                if (at >= t && at < t + step) { const double e = p[delay] * 0.01 * std::pow (0.4, k - 1); if (e > 0.03) { h = std::max (h, e); w = 1; } }
            }
            if (i == 0) h = 1;
            h *= 1 + 0.15 * p[swirl] * 0.01 * std::sin (i * 0.9);
            b[i] = mat::around (h * glow, w);
        }
    }

private:
    struct Channel { mat::HighPass hp; mat::LowPass lp; mat::Delay mod, echo, pre; mat::OnePole damp; mat::Lfo a, b; };
    Channel ch[2]; mat::Reverb verb; double sr = 48000, timeNow = 0, level = 0;
};
