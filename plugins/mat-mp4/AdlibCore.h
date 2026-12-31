#pragma once
// mat.mp4: ad-libs y profundidad en un paso.
#include "Core.h"

struct AdlibCore
{
    enum { thr, repeats, space, band, width, pan, duck, mix, time };
    static constexpr mat::Theme theme { 0xffffb02e, 0xff2a1700, 0xffffeccb };
    static constexpr double tailSeconds = 10;
    static constexpr bool usesTempo = true;
    static constexpr const char* caption = "Ecos en cuatro tiempos";
    static constexpr mat::Param params[] = {
        { "throw",   "Throw",      mat::Unit::percent, 0, 100, 45,   "Nivel del delay" },
        { "repeats", "Repeats",    mat::Unit::percent, 0, 85, 35,    "Cuántas veces repite" },
        { "space",   "Dark Space", mat::Unit::percent, 0, 100, 35,   "Reverb oscura" },
        { "band",    "Band",       mat::Unit::percent, 0, 100, 30,   "Corta graves y agudos para que el ad-lib quede atrás" },
        { "width",   "Width",      mat::Unit::percent, 0, 100, 60,   "Abre la voz a los lados" },
        { "pan",     "Pan",        mat::Unit::bipolar, -100, 100, 0, "Lado del ad-lib" },
        { "duck",    "Duck",       mat::Unit::percent, 0, 100, 50,   "El efecto baja mientras cantas" },
        { "mix",     "Mix",        mat::Unit::percent, 0, 100, 60,   "Nivel de delay y reverb" },
        { "time",    "Tiempo",     mat::Unit::choice,  0, 4, 2,      "Tiempo del delay", "1/16|1/8|1/8.|1/4|1/2" } };
    static constexpr mat::Preset presets[] = {
        { "Respuesta a la izquierda", { 40, 30, 30, 35, 40, -60, 40, 60, 2 } },
        { "Respuesta a la derecha",   { 40, 30, 30, 35, 40, 60, 40, 60, 2 } },
        { "Falsete flotando",         { 35, 45, 70, 15, 90, 0, 35, 75, 3 } },
        { "Throw de final de frase",  { 85, 60, 40, 40, 70, 0, 80, 80, 3 } } };
    static constexpr mat::Tick ticks[] = { { 0, "1" }, { 0.25f, "2" }, { 0.5f, "3" }, { 0.75f, "4" } };
    static constexpr double beats[] = { 0.25, 0.5, 0.75, 1, 2 };

    float meters[mat::numMeters] {}; // cuanto baja el efecto (0..1)

    void prepare (double newSr)
    {
        sr = newSr; verb.prepare (sr); env = 0; timeNow = 0; gain = 1;
        envA = mat::timeCoef (0.005, sr); envR = mat::timeCoef (0.18, sr);
        for (auto& k : ch) { k.hp.f.reset(); k.lp.f.reset(); k.echo.prepare (6.2, sr); k.haas.prepare (0.03, sr); k.damp.set (3800, sr); k.damp.z = 0; k.cut.set (250, sr); k.cut.z = 0; }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport& t)
    {
        const double ba = p[band] * 0.01, wi = p[width] * 0.01, wet = p[mix] * 0.01, fb = p[repeats] * 0.01;
        verb.set ({ 1.25, 3200, 0.65, 0.4 }, 1.6 + 1.6 * p[space] * 0.01);
        const double target = std::min (6.0, beats[(int) p[time]] * 60 / t.bpm) * sr;
        if (timeNow == 0) timeNow = target;
        for (auto& k : ch) { k.hp.set (40 * std::pow (20.0, ba), sr); k.lp.set (19000 * std::pow (0.16, ba), sr); }
        const double angle = (p[pan] * 0.01 + 1) * mat::pi / 4;
        const double panL = std::cos (angle) * std::sqrt (2.0), panR = std::sin (angle) * std::sqrt (2.0);

        for (int i = 0; i < n; ++i)
        {
            timeNow += 0.0003 * (target - timeNow);
            double x[2] = { l[i], r[i] };
            const double a = std::max (std::abs (x[0]), std::abs (x[1]));
            env = a + (a > env ? envA : envR) * (env - a);
            gain = mat::fromDb (-0.18 * p[duck] * mat::clamp ((mat::toDb (env) + 40) / 25, 0, 1));

            if (ba > 0.001) for (int c = 0; c < 2; ++c) x[c] = mat::lerp (x[c], ch[c].lp.run (ch[c].hp.run (x[c])), std::min (1.0, ba * 8));
            const double mono = 0.5 * (x[0] + x[1]);

            // Ping-pong: el primer eco cae a un lado y rebota al otro.
            const double e0 = ch[0].echo.read (timeNow), e1 = ch[1].echo.read (timeNow);
            ch[0].echo.push (mono * p[thr] * 0.01 + fb * ch[1].damp.low (e1));
            ch[1].echo.push (e0 * (fb > 0.02 ? std::max (fb, 0.5) : 0.0));
            const double pp = 0.35 + 0.65 * wi, eL = 0.5 * ((1 + pp) * e0 + (1 - pp) * e1), eR = 0.5 * ((1 - pp) * e0 + (1 + pp) * e1);

            double vL, vR;
            const double send = p[space] * 0.01;
            verb.run ((x[0] + 0.35 * eL) * send, (x[1] + 0.35 * eR) * send, vL, vR);

            // Ancho por retardo corto, solo en los lados.
            ch[0].haas.push (mono);
            const double side = 0.5 * wi * ch[0].haas.read (0.014 * sr);
            const double fxL = (0.8 * eL + 0.5 * ch[0].cut.high (vL)) * gain * wet, fxR = (0.8 * eR + 0.5 * ch[1].cut.high (vR)) * gain * wet;
            l[i] = (float) mat::softCeil ((x[0] + side) * panL + fxL);
            r[i] = (float) mat::softCeil ((x[1] - side) * panR + fxR);
        }
        meters[0] = (float) (1 - gain);
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        const double gap = beats[(int) p[time]] * 16, fx = (1 - 0.6 * mat::clamp (m[0], 0, 1)) * (0.3 + 0.7 * p[mix] * 0.01);
        for (int i = 0; i < mat::numBars; ++i)
        {
            double h = p[space] * 0.007 * std::exp (-i / 22.0) * fx, w = 0;
            for (int k = 0; k * gap < mat::numBars; ++k)
            {
                const int at = (int) std::lround (k * gap);
                if (i != at && i != at + 1) continue;
                const double e = k == 0 ? 1 : p[thr] * 0.01 * std::pow (std::max (0.02, p[repeats] * 0.01), k - 1) * fx * 1.3;
                if (e > h) { h = e; w = k == 0 ? 0 : 1; }
            }
            // Los ecos se dibujan alternando arriba y abajo, como rebotan a los lados.
            mat::Bar x = mat::around (h, w);
            if (w > 0) { const bool up = (int) std::lround (i / gap) % 2; const float off = (float) (0.15 * p[width] * 0.01 * (up ? -1 : 1)); x.lo = (float) mat::clamp (x.lo + off, 0, 1); x.hi = (float) mat::clamp (x.hi + off, 0, 1); }
            b[i] = x;
        }
    }

private:
    struct Channel { mat::HighPass hp; mat::LowPass lp; mat::Delay echo, haas; mat::OnePole damp, cut; };
    Channel ch[2]; mat::Reverb verb; double sr = 48000, env = 0, envA = 0, envR = 0, timeNow = 0, gain = 1;
};
