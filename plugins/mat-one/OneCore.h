#pragma once
// mat.one: tres controles. Puerta, compresion y volumen.
#include "Core.h"

struct OneCore
{
    enum { gate, comp, gain };
    static constexpr mat::Theme theme { 0xfff28482, 0xff2b0a0a, 0xffffe3e0 };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Volumen de salida según la entrada. En color, tu voz";
    static constexpr mat::Param params[] = {
        { "gate", "Gate", mat::Unit::db,      -80, -20, -80, "Silencia la pieza entre frases. A la izquierda queda apagada" },
        { "comp", "Comp", mat::Unit::percent, 0, 100, 40,    "Aprieta y trae la voz al frente, con el volumen compensado" },
        { "gain", "Gain", mat::Unit::db,      -12, 12, 0,    "Volumen de salida" } };
    static constexpr mat::Preset presets[] = {
        { "Verso parejo",      { -60, 35, 0 } },
        { "Coro al frente",    { -55, 55, 0 } },
        { "Pegado al parlante",{ -50, 80, -1 } } };
    static constexpr mat::Tick ticks[] = { { 0, "-60 dB" }, { 0.333f, "-40" }, { 0.667f, "-20" }, { 1, "0" } };

    float meters[mat::numMeters] { -90, 0 }; // entrada en dB, reduccion

    void prepare (double newSr)
    {
        sr = newSr; lev.prepare (sr); env = 0; open = 1;
        envR = mat::timeCoef (0.05, sr); up = mat::timeCoef (0.001, sr); down = mat::timeCoef (0.06, sr);
    }

    static double gateDb (double levelDb, double thr) { return thr <= -79 ? 0 : mat::clamp (2.0 * (levelDb - thr), -45, 0); }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        lev.set (p[comp] * 0.01);
        const double out = mat::fromDb (p[gain]);
        for (int i = 0; i < n; ++i)
        {
            const double a = std::max (std::abs (l[i]), std::abs (r[i]));
            env = a > env ? a : a + envR * (env - a);
            const double want = p[gate] <= -79 ? 1 : mat::fromDb (gateDb (mat::toDb (env), p[gate]));
            open = want + (want > open ? up : down) * (open - want);
            const double g = lev.run (a) * open * out;
            l[i] = (float) mat::softCeil (l[i] * g);
            r[i] = (float) mat::softCeil (r[i] * g);
        }
        meters[0] = (float) mat::toDb (env);
        meters[1] = (float) lev.comp.gr;
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        mat::Leveler k; k.set (p[comp] * 0.01);
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double in = -60 + 60 * (i + 0.5) / mat::numBars;
            const double out = in - k.comp.curve (in) + mat::toDb (k.makeup) + gateDb (in, p[gate]) + p[gain];
            b[i] = { (float) (1 - mat::clamp ((out + 60) / 60, 0.03, 1)), 1.0f, std::abs (in - m[0]) < 1.5 ? 1.0f : 0.0f };
        }
    }

private:
    mat::Leveler lev; double sr = 48000, env = 0, open = 1, envR = 0, up = 0, down = 0;
};
