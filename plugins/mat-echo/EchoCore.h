#pragma once
// mat.echo: delay a tempo con filtros, modulacion y desgaste analogo.
#include "Core.h"

struct EchoCore
{
    enum { feedback, lowcut, highcut, age, mod, rate, width, mix, time, mode };
    static constexpr mat::Theme theme { 0xffff9a5c, 0xff2b0f00, 0xffffe4d1 };
    static constexpr double tailSeconds = 14;
    static constexpr bool usesTempo = true;
    static constexpr const char* caption = "Ecos en cuatro tiempos";
    static constexpr mat::Param params[] = {
        { "feedback", "Feedback", mat::Unit::percent, 0, 90, 35,         "Cuántas veces repite" },
        { "lowcut",   "Low Cut",  mat::Unit::hz, 20, 1500, 250,          "Saca graves en cada repetición" },
        { "highcut",  "High Cut", mat::Unit::hz, 1000, 18000, 6000,      "Oscurece cada repetición" },
        { "age",      "Age",      mat::Unit::percent, 0, 100, 25,        "Desgaste análogo: saturación que crece con los ecos" },
        { "mod",      "Mod",      mat::Unit::percent, 0, 100, 10,        "Mueve el tono de los ecos" },
        { "rate",     "Rate",     mat::Unit::hz, 0.1f, 8, 0.6f,          "Velocidad de Mod" },
        { "width",    "Width",    mat::Unit::percent, 0, 100, 70,        "Apertura de los ecos" },
        { "mix",      "Mix",      mat::Unit::percent, 0, 100, 100,       "100 % si va en un envío" },
        { "time",     "Tiempo",   mat::Unit::choice, 0, 5, 3,            "Tiempo del delay", "1/16|1/8T|1/8|1/8.|1/4|1/2" },
        { "mode",     "Modo",     mat::Unit::choice, 0, 1, 1,            "Recto o rebotando a los lados", "Recto|Ping-pong" } };
    static constexpr mat::Preset presets[] = {
        { "Envío de coro",     { 35, 280, 6000, 25, 10, 0.6f, 70, 100, 3, 1 } },
        { "Negra oscura",      { 45, 350, 3200, 45, 15, 0.4f, 50, 100, 4, 1 } },
        { "Slap de cinta",     { 5, 200, 5000, 55, 20, 0.8f, 20, 100, 0, 0 } },
        { "Eco de teléfono",   { 55, 700, 2600, 70, 5, 0.5f, 60, 100, 2, 1 } } };
    static constexpr mat::Tick ticks[] = { { 0, "1" }, { 0.25f, "2" }, { 0.5f, "3" }, { 0.75f, "4" } };
    static constexpr double beats[] = { 0.25, 1.0 / 3, 0.5, 0.75, 1, 2 };

    float meters[mat::numMeters] {}; // nivel de los ecos

    void prepare (double newSr)
    {
        sr = newSr; timeNow = 0; level = 0; lfo.p = 0;
        for (auto& k : ch) { k.hp.f.reset(); k.lp.f.reset(); k.shape.prepare (sr); k.line.prepare (6.3, sr); }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport& t)
    {
        const double target = std::min (6.0, beats[(int) p[time]] * 60 / t.bpm) * sr, fb = p[feedback] * 0.01, ag = p[age] * 0.01, wet = p[mix] * 0.01;
        const double w = 0.5 * p[width] * 0.01, sway = p[mod] * 0.01 * 0.0022 * sr / std::max (0.6, (double) p[rate]);
        const bool pong = p[mode] > 0.5f;
        if (timeNow == 0) timeNow = target;
        for (auto& k : ch) { k.hp.set (p[lowcut], sr); k.lp.set (p[highcut] * (1 - 0.35 * ag), sr); }
        for (int i = 0; i < n; ++i)
        {
            timeNow += 0.0003 * (target - timeNow);
            const double at = std::max (2.0, timeNow + sway * lfo.run (p[rate], sr));
            const double e0 = ch[0].line.read (at), e1 = ch[1].line.read (at), mono = 0.5 * (l[i] + r[i]);
            const double in0 = pong ? mono + fb * e1 : l[i] + fb * e0, in1 = pong ? e0 : r[i] + fb * e1;
            // Filtro y desgaste dentro del bucle: cada vuelta suena mas gastada. El limite evita que se dispare.
            ch[0].line.push (wear (ch[0], in0, ag)); ch[1].line.push (pong ? 0.92 * in1 : wear (ch[1], in1, ag));
            const double a = (0.5 + w) * e0 + (0.5 - w) * e1, b = (0.5 - w) * e0 + (0.5 + w) * e1;
            level = std::max (std::abs (a) + std::abs (b), level * (1 - 4 / sr));
            l[i] = (float) mat::lerp (l[i], a, wet);
            r[i] = (float) mat::lerp (r[i], b, wet);
        }
        meters[0] = (float) level;
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        const double gap = beats[(int) p[time]] * 16, glow = 0.75 + 0.25 * mat::clamp (m[0] * 2, 0, 1); const bool pong = p[mode] > 0.5f;
        for (int i = 0; i < mat::numBars; ++i) b[i] = mat::around (0, 0);
        for (int k = 0; k * gap < mat::numBars - 1; ++k)
        {
            const int at = (int) std::lround (k * gap);
            const double h = k == 0 ? 1 - 0.7 * p[mix] * 0.01 : glow * std::pow (std::max (0.02, p[feedback] * 0.01), pong ? (k - 1) / 2 : k - 1);
            mat::Bar x = mat::around (h * 0.9, k == 0 ? 0 : 1);
            const float off = pong && k > 0 ? (float) (0.15 * p[width] * 0.01 * (k % 2 ? -1 : 1)) : 0;
            x.lo = (float) mat::clamp (x.lo + off, 0, 1); x.hi = (float) mat::clamp (x.hi + off, 0, 1);
            b[at] = x; if (at + 1 < mat::numBars && gap > 5) b[at + 1] = x;
        }
    }

private:
    struct Channel { mat::HighPass hp; mat::LowPass lp; mat::Shaper shape; mat::Delay line; };
    static double wear (Channel& k, double x, double ag) { return 1.4 * std::tanh (k.shape.run (k.lp.run (k.hp.run (x)), ag * 0.6) / 1.4); }
    Channel ch[2]; mat::Lfo lfo; double sr = 48000, timeNow = 0, level = 0;
};
