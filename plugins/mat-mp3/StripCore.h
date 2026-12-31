#pragma once
// mat.mp3: vocal strip calibrado para AT2020 y baritenor.
#include "Core.h"

struct StripCore
{
    enum { body, clean, glue, crisp, guard, output, mode };
    static constexpr mat::Theme theme { 0xffb9f227, 0xff122003, 0xffeeffc4 };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Curva de tu voz. Se angosta al comprimir";
    static constexpr mat::Param params[] = {
        { "body",   "Body",    mat::Unit::percent, 0, 100, 40, "Peso de tus graves" },
        { "clean",  "Clean",   mat::Unit::percent, 0, 100, 50, "Saca el cajón de 250 a 350 Hz" },
        { "glue",   "Glue",    mat::Unit::percent, 0, 100, 50, "Doble compresión en serie" },
        { "crisp",  "Crisp",   mat::Unit::percent, 0, 100, 40, "Presencia y aire" },
        { "guard",  "S Guard", mat::Unit::percent, 0, 100, 50, "El domador de mat.zip, integrado" },
        { "output", "Output",  mat::Unit::db,      -12, 12, 0, "Volumen de salida" },
        { "mode",   "Modo",    mat::Unit::choice,  0, 1, 0,    "Cambia dónde actúan Body y Crisp", "Verso|Coro" } };
    static constexpr mat::Preset presets[] = {
        { "Verso íntimo",   { 55, 50, 45, 30, 45, 0, 0 } },
        { "Coro abierto",   { 30, 55, 60, 60, 60, 0, 1 } },
        { "Falsete limpio", { 10, 40, 50, 45, 50, 0, 1 } },
        { "Solo ordenar",   { 15, 45, 30, 10, 30, 0, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "60 Hz" }, { 0.21f, "200" }, { 0.493f, "1 kHz" }, { 0.736f, "4" }, { 0.897f, "10" }, { 1, "18 kHz" } };

    float meters[mat::numMeters] {}; // compresion, eses

    void prepare (double newSr)
    {
        sr = newSr; one.prepare (sr); two.prepare (sr); tamer.prepare (sr);
        for (auto& c : ch) { c.hp.f.reset(); c.body.f.reset(); c.box.f.reset(); c.pres.f.reset(); c.air.z = 0; c.hp.set (hpHz, sr); c.box.set (300, 1.0, sr); c.air.set (9000, sr); }
    }

    struct Eq { double bodyHz, bodyDb, boxDb, presHz, presDb, airDb; };
    static Eq eq (const float* p)
    {
        const bool chorus = p[mode] > 0.5f;
        const double b = p[body] * 0.01, k = p[clean] * 0.01, c = p[crisp] * 0.01;
        return chorus ? Eq { 200, 3.0 * b, -7 * k, 2800, 4.0 * c, 7.5 * c }
                      : Eq { 160, 6.0 * b, -7 * k, 2500, 2.5 * c, 5.0 * c };
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        const auto e = eq (p);
        const double g = p[glue] * 0.01;
        // Los tiempos de tu cadena actual: 15/100 ms a 4:1 y despues 10/150 ms a 2:1.
        one.set (-4 - 30 * g, 1 + 3 * std::min (1.0, g * 2), 6, 0.015, 0.10);
        two.set (-5 - 22 * g, 1 + std::min (1.0, g * 2), 8, 0.010, 0.15);
        const double c1 = one.curve (-10), makeup = mat::fromDb (0.75 * (c1 + two.curve (-10 - c1)));
        const double out = mat::fromDb (p[output]);
        const double gb = mat::fromDb (e.bodyDb), gx = mat::fromDb (e.boxDb), gp = mat::fromDb (e.presDb), ga = mat::fromDb (e.airDb);
        for (auto& c : ch) { c.body.set (e.bodyHz, 0.8, sr); c.pres.set (e.presHz, 0.7, sr); }

        float* d[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double x[2] = { ch[0].hp.run (l[i]), ch[1].hp.run (r[i]) };
            const double g1 = one.run (std::max (std::abs (x[0]), std::abs (x[1])));
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[c];
                d[c][i] = (float) k.air.highShelf (k.pres.run (k.box.run (k.body.run (x[c] * g1, gb), gx), gp), ga);
            }
        }
        mat::TamerParams t; t.tame = p[guard] * 0.01; t.focusHz = 6500; t.airKeep = 0.7;
        tamer.setParams (t);
        meters[1] = (float) tamer.process (d, 2, n);
        for (int i = 0; i < n; ++i)
        {
            const double g2 = two.run (std::max (std::abs (l[i]), std::abs (r[i]))) * makeup * out;
            l[i] = (float) mat::softCeil (l[i] * g2);
            r[i] = (float) mat::softCeil (r[i] * g2);
        }
        meters[0] = (float) (one.gr + two.gr);
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        const auto e = eq (p);
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double f = mat::barFreq (i), w = f / hpHz;
            const double cut = 10 * std::log10 (w * w * w * w / (1 + w * w * w * w));
            const double dB = mat::bellDb (f, e.bodyHz, 0.8, e.bodyDb) + mat::bellDb (f, 300, 1.0, e.boxDb) + mat::bellDb (f, e.presHz, 0.7, e.presDb) + mat::highShelfDb (f, 9000, e.airDb);
            const double ess = mat::BrightnessTamer::responseDb (f, 6500, 0.7, std::max (0.0f, m[1]));
            b[i] = mat::curveBar (dB, 0.018 * std::max (0.0f, m[0]) - 0.035 * (ess + cut * 1.5));
        }
    }

private:
    static constexpr double hpHz = 85;
    struct Channel { mat::HighPass hp; mat::Bell body, box, pres; mat::OnePole air; };
    Channel ch[2]; mat::Comp one, two; mat::BrightnessTamer tamer; double sr = 48000;
};
