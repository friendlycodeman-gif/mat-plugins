#pragma once
// mat.eq: ecualizador de voz de cinco pasos.
#include "Core.h"

struct EqCore
{
    enum { lowcut, low, lowfreq, mid, midfreq, air, airfreq, highcut, output };
    static constexpr mat::Theme theme { 0xffdfe4ea, 0xff101820, 0xffffffff };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Curva del ecualizador";
    static constexpr mat::Param params[] = {
        { "lowcut",  "Low Cut",   mat::Unit::hz, 20, 800, 90,         "Corta retumbe y graves, 18 dB por octava" },
        { "low",     "Low",       mat::Unit::db, -12, 12, 0,          "Sube o baja todo lo que está bajo Low Freq" },
        { "lowfreq", "Low Freq",  mat::Unit::hz, 80, 4000, 250,       "Hasta dónde llega Low" },
        { "mid",     "Presence",  mat::Unit::db, -12, 12, 0,          "Campana ancha de presencia o de limpieza" },
        { "midfreq", "Pres Freq", mat::Unit::hz, 200, 8000, 3500,     "Centro de Presence. Cerca de 300 Hz sirve para sacar cajón" },
        { "air",     "Air",       mat::Unit::db, -12, 12, 0,          "Campana angosta de aire" },
        { "airfreq", "Air Freq",  mat::Unit::hz, 6000, 16000, 14000,  "Centro de Air" },
        { "highcut", "High Cut",  mat::Unit::hz, 2000, 20000, 20000,  "Corta agudos. Al máximo queda apagado" },
        { "output",  "Output",    mat::Unit::db, -12, 12, 0,          "Volumen de salida" } };
    static constexpr mat::Preset presets[] = {
        { "Curva de la captura",  { 110, -6.6f, 3300, 7, 3600, 9, 14300, 20000, 3 } },
        { "Esa curva para AT2020",{ 100, -3.5f, 2500, 3.5f, 3300, 4, 14000, 20000, 1.5f } },
        { "Verso con cuerpo",     { 80, 2, 200, -2.5f, 320, 2.5f, 12000, 20000, 0 } },
        { "Teléfono",             { 450, 0, 250, 6, 1800, 0, 12000, 3200, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "60 Hz" }, { 0.21f, "200" }, { 0.493f, "1 kHz" }, { 0.736f, "4" }, { 0.897f, "10" }, { 1, "18 kHz" } };
    static constexpr double midQ = 0.9, airQ = 2.0;

    float meters[mat::numMeters] {};

    void prepare (double newSr)
    {
        sr = newSr;
        for (auto& c : ch) { c.hp.f.reset(); c.lp.f.reset(); c.mid.f.reset(); c.air.f.reset(); c.hp1.z = c.low.z = 0; }
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        const double gl = mat::fromDb (p[low]), gm = mat::fromDb (p[mid]), ga = mat::fromDb (p[air]), out = mat::fromDb (p[output]);
        const bool closed = p[highcut] < 19500;
        float* d[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            auto& k = ch[c];
            k.hp.set (p[lowcut], sr, 1.0); k.hp1.set (p[lowcut], sr); k.low.set (p[lowfreq], sr);
            k.mid.set (p[midfreq], midQ, sr); k.air.set (p[airfreq], airQ, sr); k.lp.set (p[highcut], sr);
            for (int i = 0; i < n; ++i)
            {
                double x = k.low.lowShelf (k.hp1.high (k.hp.run (d[c][i])), gl);
                x = k.air.run (k.mid.run (x, gm), ga);
                const double cut = k.lp.run (x);
                d[c][i] = (float) (out * (closed ? cut : x));
            }
        }
    }

    static double curveDb (const float* p, double f)
    {
        const double w = p[lowcut] / f, h = f / p[highcut];
        double dB = -10 * std::log10 (1 + std::pow (w, 6)) + mat::lowShelfDb (f, p[lowfreq], p[low])
                  + mat::bellDb (f, p[midfreq], midQ, p[mid]) + mat::bellDb (f, p[airfreq], airQ, p[air]) + p[output];
        if (p[highcut] < 19500) dB -= 10 * std::log10 (1 + std::pow (h, 4));
        return dB;
    }

    static void bars (const float* p, const float*, mat::Bar* b)
    { for (int i = 0; i < mat::numBars; ++i) b[i] = mat::curveBar (curveDb (p, mat::barFreq (i)) * 0.8); }

private:
    struct Channel { mat::HighPass hp; mat::Pole hp1, low; mat::Bell mid, air; mat::LowPass lp; };
    Channel ch[2]; double sr = 48000;
};
