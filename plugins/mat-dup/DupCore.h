#pragma once
// mat.dup: doblaje automatico. Una o dos copias que flotan en tiempo y tono, como cinta.
#include "Core.h"

struct DupCore
{
    enum { level, time, wow, speed, drive, width, dry, output, voices };
    static constexpr mat::Theme theme { 0xffd9a066, 0xff24140a, 0xffffecd6 };
    static constexpr double tailSeconds = 0.5;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "En claro tu voz, en color la copia";
    static constexpr mat::Param params[] = {
        { "level",  "Doble",  mat::Unit::percent, 0, 100, 55,  "Volumen de las copias" },
        { "time",   "Time",   mat::Unit::ms, 2, 60, 22,        "Atraso de la copia. Corto suena a flanger, largo a segunda toma" },
        { "wow",    "Wow",    mat::Unit::percent, 0, 100, 35,  "Cuánto flota el tono" },
        { "speed",  "Speed",  mat::Unit::hz, 0.1f, 4, 0.5f,    "Velocidad de ese movimiento" },
        { "drive",  "Drive",  mat::Unit::percent, 0, 100, 25,  "Saturación de cinta en la copia" },
        { "width",  "Width",  mat::Unit::percent, 0, 100, 80,  "Separa las dos copias a los lados" },
        { "dry",    "Voz",    mat::Unit::percent, 0, 100, 100, "Tu voz original. En 0 si va en un envío" },
        { "output", "Output", mat::Unit::db, -12, 12, 0,       "Volumen de salida" },
        { "voices", "Copias", mat::Unit::choice, 0, 1, 1,      "Una al centro o dos a los lados", "Una copia|Dos copias" } };
    static constexpr mat::Preset presets[] = {
        { "Doble de coro",     { 55, 22, 35, 0.5f, 25, 90, 100, 0, 1 } },
        { "Envío",             { 80, 20, 35, 0.5f, 30, 90, 0, 0, 1 } },
        { "Segunda toma",      { 45, 38, 45, 0.3f, 15, 40, 100, 0, 0 } },
        { "Flanger de cinta",  { 90, 3, 25, 0.2f, 40, 50, 100, 0, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "0 ms" }, { 0.5f, "30" }, { 1, "60 ms" } };

    float meters[mat::numMeters] {}; // desfase actual, -1..1

    void prepare (double newSr)
    {
        sr = newSr; line.prepare (0.12, sr); shape.prepare (sr); tone.set (7500, sr); tone.z = 0; timeNow = 0;
        for (int i = 0; i < 4; ++i) lfo[i].p = 0.21 * i;
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        const double lv = p[level] * 0.01, dr = p[drive] * 0.01, w = p[width] * 0.01, direct = p[dry] * 0.01, out = mat::fromDb (p[output]);
        const double target = p[time] * 0.001 * sr;
        if (timeNow == 0) timeNow = target;
        // El recorrido se limita al desafinar: a mas velocidad, menos viaje. Nunca pasa de unos 25 centesimos.
        const double sway = std::min (0.85 * p[time] * 0.001, p[wow] * 0.01 * 0.0022 / std::max (0.15, (double) p[speed])) * sr;
        const bool two = p[voices] > 0.5f;
        for (int i = 0; i < n; ++i)
        {
            timeNow += 0.0006 * (target - timeNow);
            line.push (tone.low (shape.run (0.5 * (l[i] + r[i]) * (1 + dr), dr * 0.8)) / (1 + 0.8 * dr));
            // Dos ondas sin relacion exacta: el movimiento no se repite de forma evidente.
            const double a = 0.62 * lfo[0].run (p[speed], sr) + 0.38 * lfo[1].run (p[speed] * 1.73, sr);
            const double b = 0.62 * lfo[2].run (p[speed] * 0.89, sr) + 0.38 * lfo[3].run (p[speed] * 1.57, sr);
            double x = line.read (timeNow + sway * a), y = two ? line.read (timeNow * 1.27 + sway * b) : x;
            const double sideL = two ? 0.5 * ((1 + w) * x + (1 - w) * y) : x, sideR = two ? 0.5 * ((1 - w) * x + (1 + w) * y) : x;
            l[i] = (float) mat::softCeil (out * (direct * l[i] + 0.85 * lv * sideL));
            r[i] = (float) mat::softCeil (out * (direct * r[i] + 0.85 * lv * sideR));
            meters[0] = (float) a;
        }
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        const double shift = (p[time] + 6 * p[wow] * 0.01 * m[0]) / 60 * mat::numBars;
        for (int i = 0; i < mat::numBars; ++i)
        {
            // Tu silaba empieza en 0; la copia, con el atraso elegido.
            auto syllable = [] (double t) { return t < 0 ? 0.0 : std::exp (-t / 9) * std::min (1.0, (t + 1) / 2); };
            const double mine = syllable (i) * p[dry] * 0.01, copy = syllable (i - shift) * p[level] * 0.01;
            b[i] = mat::around (std::max (mine, copy) * 1.2, copy > mine ? 1 : 0);
        }
    }

private:
    mat::Delay line; mat::Shaper shape; mat::OnePole tone; mat::Lfo lfo[4]; double sr = 48000, timeNow = 0;
};
