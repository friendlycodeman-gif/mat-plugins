#pragma once
// mat.six: seis efectos de voz en un panel, cada uno con tres caracteres.
#include "Core.h"

struct SixCore
{
    enum { input, bass, treble, squash, reverb, delay, pitch, output, bassM, trebleM, squashM, reverbM, delayM, pitchM };
    static constexpr mat::Theme theme { 0xffffd23f, 0xff2a1f00, 0xfffff3c4 };
    static constexpr double tailSeconds = 6;
    static constexpr bool usesTempo = true;
    static constexpr const char* caption = "Cuánto usas de cada efecto";
    static constexpr mat::Param params[] = {
        { "input",   "Input",  mat::Unit::db,      -12, 12, 0,  "Cuánto empuja la voz al compresor" },
        { "bass",    "Bajos",  mat::Unit::percent, 0, 100, 25,  "Peso" },
        { "treble",  "Agudos", mat::Unit::percent, 0, 100, 35,  "Brillo" },
        { "squash",  "Comp",   mat::Unit::percent, 0, 100, 40,  "Compresión" },
        { "reverb",  "Reverb", mat::Unit::percent, 0, 100, 0,   "Reverb" },
        { "delay",   "Delay",  mat::Unit::percent, 0, 100, 15,  "Delay" },
        { "pitch",   "Doble",  mat::Unit::percent, 0, 100, 0,   "Copias desafinadas a los lados" },
        { "output",  "Output", mat::Unit::db,      -12, 12, 0,  "Volumen de salida" },
        { "bassM",   "Bajos",  mat::Unit::choice, 0, 2, 0, "Zona de los bajos", "Sub|Bajo|Medio" },
        { "trebleM", "Agudos", mat::Unit::choice, 0, 2, 1, "Zona del brillo", "Filo|Alto|Aire" },
        { "squashM", "Comp",   mat::Unit::choice, 0, 2, 1, "Carácter del compresor", "Suave|Punch|Muro" },
        { "reverbM", "Reverb", mat::Unit::choice, 0, 2, 1, "Espacio", "Corta|Sala|Larga" },
        { "delayM",  "Delay",  mat::Unit::choice, 0, 2, 1, "Tiempo del delay", "Slap|1/8|1/4" },
        { "pitchM",  "Doble",  mat::Unit::choice, 0, 2, 0, "Apertura del doble", "Leve|Ancho|Mega" } };
    static constexpr mat::Preset presets[] = {
        { "Como la captura", { 0, 45, 55, 50, 0, 40, 0, 0,   0, 1, 1, 1, 1, 0 } },
        { "Verso íntimo",    { 0, 35, 25, 35, 10, 10, 0, 0,  1, 1, 0, 0, 0, 0 } },
        { "Coro ancho",      { 0, 20, 50, 55, 25, 20, 45, 0, 1, 2, 1, 1, 1, 1 } },
        { "Ad-lib perdido",  { 0, 0, 45, 70, 60, 45, 70, 0,  1, 0, 2, 2, 2, 2 } } };
    static constexpr mat::Tick ticks[] = { { 0.083f, "Bajos" }, { 0.25f, "Agud." }, { 0.417f, "Comp" }, { 0.583f, "Rev." }, { 0.75f, "Delay" }, { 0.917f, "Doble" } };

    float meters[mat::numMeters] {}; // reduccion

    void prepare (double newSr)
    {
        sr = newSr; comp.prepare (sr); verb.prepare (sr); timeNow = 0;
        for (auto& k : ch) { k.bass.f.reset(); k.edge.f.reset(); k.high.z = 0; k.echo.prepare (2.2, sr); k.damp.z = 0; k.damp.set (4500, sr); k.thin.z = 0; k.thin.set (250, sr); k.shift.prepare (sr); }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport& t)
    {
        static constexpr double bassHz[] = { 85, 160, 300 }, bassQ[] = { 0.8, 0.8, 0.9 }, highHz[] = { 3500, 7000, 12000 };
        static constexpr double ratio[] = { 3, 6, 20 }, att[] = { 0.012, 0.008, 0.0005 }, rel[] = { 0.18, 0.06, 0.05 };
        static constexpr double cents[] = { 7, 11, 22 }, beats[] = { 0, 0.5, 1 }, decay[] = { 0.6, 1.6, 3.2 };
        static constexpr mat::Reverb::Voicing rooms[] = { { 0.4, 8000, 0.6, 0.15 }, { 0.8, 7000, 0.68, 0.3 }, { 1.25, 5000, 0.65, 0.4 } };

        const int mB = (int) p[bassM], mT = (int) p[trebleM], mC = (int) p[squashM], mR = (int) p[reverbM], mD = (int) p[delayM], mP = (int) p[pitchM];
        const double a = p[squash] * 0.01, in = mat::fromDb (p[input]), out = mat::fromDb (p[output]);
        comp.set (-8 - 32 * a, 1 + (ratio[mC] - 1) * std::min (1.0, a * 2), mC == 2 ? 3 : 8, att[mC], rel[mC]);
        const double makeup = mat::fromDb (0.75 * comp.curve (-12));
        const double gb = mat::fromDb (0.09 * p[bass]), gt = mat::fromDb (0.10 * p[treble]);
        const double target = mD == 0 ? 0.115 * sr : std::min (2.0, beats[mD] * 60 / t.bpm) * sr;
        if (timeNow == 0) timeNow = target;
        verb.set (rooms[mR], decay[mR]);
        const double rv = p[reverb] * 0.01 * 0.32, dl = p[delay] * 0.01 * 0.5, db = p[pitch] * 0.01 * 0.6;
        for (auto& k : ch) { k.bass.set (bassHz[mB], bassQ[mB], sr); k.edge.set (3500, 0.8, sr); k.high.set (highHz[mT], sr); }

        for (int i = 0; i < n; ++i)
        {
            timeNow += 0.0004 * (target - timeNow);
            const double g = comp.run (in * std::max (std::abs (l[i]), std::abs (r[i]))) * makeup * in;
            double y[2] = { l[i] * g, r[i] * g }, e[2], v[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                y[c] = k.bass.run (y[c], gb);
                const double edge = k.edge.run (y[c], mT == 0 ? gt : 1), high = k.high.highShelf (edge, mT == 0 ? 1 : gt);
                y[c] = mT == 0 ? edge : high;
            }
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                e[c] = k.echo.read (timeNow);
                k.echo.push (k.thin.high (y[c]) + (mD == 0 ? 0.08 : 0.32) * k.damp.low (e[c]));
            }
            const double mono = 0.5 * (y[0] + y[1]);
            const double up = ch[0].shift.run (mono, cents[mP], sr), dn = ch[1].shift.run (mono, -cents[mP], sr);
            verb.run (y[0] + dl * e[0], y[1] + dl * e[1], v[0], v[1]);
            l[i] = (float) mat::softCeil (out * (y[0] + dl * e[0] + rv * v[0] + db * up));
            r[i] = (float) mat::softCeil (out * (y[1] + dl * e[1] + rv * v[1] + db * dn));
        }
        meters[0] = (float) comp.gr;
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double at = (i + 0.5) * 6 / mat::numBars; const int k = std::min (5, (int) at); const double in = at - k;
            const bool gap = in < 0.09 || in > 0.91;
            const int third = std::min (2, (int) (in * 3)); // el tercio en color es el caracter elegido
            const double h = gap ? 0.0 : p[bass + k] * 0.01;
            const bool on = ! gap && third == (int) p[bassM + k] && h > 0.005;
            b[i] = { (float) (1 - std::max (0.03, h - (k == 2 ? 0.01 * mat::clamp (m[0], 0, 20) : 0))), 1.0f, on ? 1.0f : 0.0f };
        }
    }

private:
    struct Channel { mat::Bell bass, edge; mat::Pole high, damp, thin; mat::Delay echo; mat::MicroShift shift; };
    Channel ch[2]; mat::Comp comp; mat::Reverb verb; double sr = 48000, timeNow = 0;
};
