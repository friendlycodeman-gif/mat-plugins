#pragma once
// mat.exe: glitch, voz encriptada, bitcrusher y radio.
#include "Core.h"

struct ExeCore
{
    enum { stutter, encrypt, pitch, crush, drive, radio, wide, mix };
    static constexpr mat::Theme theme { 0xff3df08a, 0xff03200f, 0xffcfffe2 };
    static constexpr double tailSeconds = 1;
    static constexpr bool usesTempo = true;
    static constexpr const char* caption = "01010100 01010001";
    static constexpr mat::Param params[] = {
        { "stutter", "Stutter", mat::Unit::percent, 0, 100, 0,   "Repite pedazos al ritmo del proyecto" },
        { "encrypt", "Encrypt", mat::Unit::percent, 0, 100, 35,  "Voz robótica afinada en Pitch" },
        { "pitch",   "Pitch",   mat::Unit::hz,      55, 220, 110,"Nota del robot. 110 Hz es A2" },
        { "crush",   "Crush",   mat::Unit::percent, 0, 100, 25,  "Baja la resolución digital" },
        { "drive",   "Drive",   mat::Unit::percent, 0, 100, 20,  "Saturación" },
        { "radio",   "Radio",   mat::Unit::percent, 0, 100, 0,   "Filtro de teléfono" },
        { "wide",    "Wide",    mat::Unit::percent, 0, 100, 40,  "Chorus digital hacia los lados" },
        { "mix",     "Mix",     mat::Unit::percent, 0, 100, 100, "Mezcla con la voz original" } };
    static constexpr mat::Preset presets[] = {
        { "TQ encriptado",  { 0, 60, 110, 30, 20, 15, 50, 85 } },
        { "Llamada perdida",{ 0, 0, 110, 20, 45, 85, 0, 100 } },
        { "Glitch de puente",{ 45, 15, 110, 35, 25, 10, 60, 100 } },
        { "Ad-lib digital", { 0, 20, 220, 25, 30, 30, 80, 70 } },
        { "Archivo corrupto",{ 75, 45, 82, 70, 50, 25, 70, 100 } } };
    static constexpr mat::Tick ticks[] = { { 0, "T" }, { 0.5f, "Q" } };

    float meters[mat::numMeters] {}; // nivel de salida, repitiendo

    void prepare (double newSr)
    {
        sr = newSr; level = 0; phase = hold = 0; step = -1; repeating = false; blend = 0; since = slice = 0;
        for (int c = 0; c < 2; ++c) { auto& k = ch[c]; k.past.prepare (1.6, sr); k.wide.prepare (0.04, sr); k.held = 0; k.shape.prepare (sr); k.hp.f.reset(); k.lp.f.reset(); }
        a.p = 0; b.p = 0.3; seed = 1;
        for (int i = 0; i < bands; ++i)
        {
            const double f = 130 * std::pow (65.0, i / (bands - 1.0));
            voc[i].in.set (f, 4.5, sr); voc[i].out.set (f, 4.5, sr); voc[i].in.reset(); voc[i].out.reset(); voc[i].env = 0;
        }
        envC = mat::timeCoef (0.008, sr);
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport& t)
    {
        const double enc = p[encrypt] * 0.01, cr = p[crush] * 0.01, dr = p[drive] * 0.01, ra = p[radio] * 0.01, wi = p[wide] * 0.01, wet = p[mix] * 0.01;
        const double perSample = t.bpm / (60 * sr);
        const double levels = std::pow (2.0, 13 - 9.5 * cr), holdStep = std::min (1.0, 24000 * std::pow (0.16, cr) / sr);
        const double inc = p[pitch] / sr;
        for (auto& k : ch) { k.hp.set (60 * std::pow (8.0, ra), sr, 0.707 + 0.5 * ra); k.lp.set (18000 * std::pow (0.17, ra), sr, 0.707 + 0.5 * ra); }
        const double fade = 1 / (0.003 * sr);
        double ppq = t.ppq;

        for (int i = 0; i < n; ++i, ppq += perSample)
        {
            const double dry[2] = { l[i], r[i] };
            for (int c = 0; c < 2; ++c) ch[c].past.push (dry[c]);

            // Stutter: en cada corchea decide si repite el trozo recien cantado.
            const long now = (long) std::floor (ppq * 2);
            if (now != step)
            {
                step = now;
                const uint32_t h = (uint32_t) now * 2654435761u;
                repeating = ((h >> 8) & 1023) < p[stutter] * 0.01 * 900;
                if (repeating) { slice = std::min (0.7 * sr, ((h >> 20) & 1 ? 0.125 : 0.25) / perSample); since = 0; }
            }
            blend = mat::clamp (blend + (repeating ? fade : -fade), 0, 1);
            double x[2] = { dry[0], dry[1] };
            if (blend > 0)
            {
                // Lee siempre el mismo trozo: el inicio queda "slice" muestras atras del corte.
                const double inside = std::fmod (since, slice), back = since - inside + slice;
                const double edge = std::min (1.0, std::min (inside, slice - inside) * fade);
                for (int c = 0; c < 2; ++c) x[c] = mat::lerp (dry[c], ch[c].past.read (std::min (back + 1, 1.5 * sr)) * edge, blend);
                since += 1;
            }

            const double robot = enc > 0.001 ? vocode (0.5 * (x[0] + x[1]), inc) : 0;
            hold += holdStep; const bool take = hold >= 1; if (take) hold -= 1;

            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                double v = x[c] * std::cos (enc * mat::pi / 2) + robot * std::sin (enc * mat::pi / 2);

                if (take) k.held = std::round (v * levels) / levels;
                v = mat::lerp (v, k.held, std::min (1.0, cr * 5));

                v = k.shape.run (v * (1 + 2 * dr), dr) / (1 + 1.4 * dr);
                if (ra > 0.001) { const double f = k.lp.run (k.hp.run (v)); v = mat::lerp (v, std::tanh (f * (1 + 2 * ra)) / (1 + 0.6 * ra), std::min (1.0, ra * 4)); }
                k.wide.push (v); y[c] = v;
            }
            // El ancho va solo en los lados: en mono se cancela y la voz no se hunde.
            const double side = 0.55 * wi * (ch[0].wide.read ((0.013 + 0.004 * a.run (0.6, sr)) * sr) - 0.6 * ch[1].wide.read ((0.021 + 0.005 * b.run (0.43, sr)) * sr));
            l[i] = (float) mat::lerp (dry[0], mat::softCeil (y[0] + side), wet);
            r[i] = (float) mat::lerp (dry[1], mat::softCeil (y[1] - side), wet);
            level = std::max ((double) std::abs (l[i]), level * (1 - 6 / sr));
        }
        meters[0] = (float) level; meters[1] = (float) blend;
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        // "TQ" en binario: cada bit son cuatro barras.
        static constexpr const char* bits = "0101010001010001";
        const double e = p[encrypt] * 0.01, cr = p[crush] * 0.01, amp = 0.45 + 0.4 * mat::clamp (m[0] * 1.6, 0, 1);
        const int group = 1 + (int) (cr * 7);
        for (int i = 0; i < mat::numBars; ++i)
        {
            int k = i / group * group;
            if (m[1] > 0.5f) k %= 16;
            const bool one = bits[k / 4] == '1';
            const double wave = 0.45 + 0.35 * std::sin (k * 0.55) * std::cos (k * 0.21);
            const double tele = 1 - p[radio] * 0.01 * std::pow (std::abs (i - 31.5) / 32, 2) * 0.8;
            b[i] = mat::around (amp * tele * mat::lerp (wave, one ? 1.0 : 0.25, 0.25 + 0.75 * e), one ? 1 : 0);
        }
    }

private:
    // Vocoder de 18 bandas: tu voz pone las palabras, una sierra pone la nota.
    static constexpr int bands = 18;
    struct Band { mat::Svf in, out; double env = 0; };

    double vocode (double x, double inc)
    {
        phase += inc; if (phase >= 1) phase -= 1;
        double saw = 2 * phase - 1;
        if (phase < inc)          { const double t = phase / inc;           saw -= t + t - t * t - 1; }
        else if (phase > 1 - inc) { const double t = (phase - 1) / inc;     saw -= t * t + t + t + 1; }
        seed = seed * 1664525u + 1013904223u;
        const double noise = (double) seed / 2147483648.0 - 1;
        double sum = 0;
        for (int i = 0; i < bands; ++i)
        {
            auto& b = voc[i];
            b.in.process (x);
            b.env = std::abs (b.in.bp) + envC * (b.env - std::abs (b.in.bp));
            // Arriba manda el ruido, para que se entiendan las consonantes.
            b.out.process (i > 13 ? 0.4 * saw + 0.5 * noise : saw);
            sum += b.out.bp * b.env * (1 + 0.12 * i);
        }
        return 3.1 * sum;
    }

    Band voc[bands]; double envC = 0; uint32_t seed = 1;
    struct Channel { mat::Delay past, wide; mat::Shaper shape; mat::HighPass hp; mat::LowPass lp; double held = 0; };
    Channel ch[2]; mat::Lfo a, b;
    double sr = 48000, level = 0, phase = 0, hold = 0, blend = 0, since = 0, slice = 1; long step = -1; bool repeating = false;
};
