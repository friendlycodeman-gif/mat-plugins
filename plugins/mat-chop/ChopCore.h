#pragma once
// mat.chop: volumen ritmico para vocal chops, pads y bajos.
#include "Core.h"

struct ChopCore
{
    enum { depth, length, curve, smooth, swing, rate, shape };
    static constexpr mat::Theme theme { 0xff35e0f0, 0xff02242b, 0xffd0f9ff };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = true;
    static constexpr const char* caption = "Volumen en un compás. En color, dónde vas";
    static constexpr mat::Param params[] = {
        { "depth",  "Depth",  mat::Unit::percent, 0, 100, 90,   "Cuánto baja el volumen" },
        { "length", "Length", mat::Unit::percent, 5, 100, 60,   "Cuánto dura el movimiento dentro de cada golpe" },
        { "curve",  "Curve",  mat::Unit::bipolar, -100, 100, 0, "Forma de la subida o la caída" },
        { "smooth", "Smooth", mat::Unit::ms,      0.5f, 20, 3,  "Redondea los bordes para evitar clics" },
        { "swing",  "Swing",  mat::Unit::percent, 0, 100, 0,    "Atrasa los golpes pares" },
        { "rate",   "Rate",   mat::Unit::choice,  0, 4, 0,      "Figura", "1/4|1/8|1/8T|1/16|1/32" },
        { "shape",  "Forma",  mat::Unit::choice,  0, 2, 0,      "Sidechain sube, Gate corta, Rampa cae", "Sidechain|Gate|Rampa" } };
    static constexpr mat::Preset presets[] = {
        { "Bombeo de bombo",  { 90, 60, 20, 3, 0, 0, 0 } },
        { "Chop en semicorcheas", { 100, 55, 0, 2, 0, 3, 1 } },
        { "Tresillo flotando",{ 80, 90, 0, 6, 0, 2, 2 } },
        { "Corte con swing",  { 100, 50, 0, 2, 55, 3, 1 } },
        { "Respiro suave",    { 45, 85, -20, 15, 0, 0, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "1" }, { 0.25f, "2" }, { 0.5f, "3" }, { 0.75f, "4" } };
    static constexpr double beats[] = { 1, 0.5, 1.0 / 3, 0.25, 0.125 };

    float meters[mat::numMeters] {}; // posicion en el compas (0..1)

    static double gainAt (const float* p, double ppq)
    {
        const double b = beats[(int) p[rate]], pair = ppq / (2 * b), u = pair - std::floor (pair), split = 0.5 + 0.0016 * p[swing];
        const double phase = u < split ? u / split : (u - split) / (1 - split);
        const double t = std::min (1.0, phase / (p[length] * 0.01)), bend = std::pow (4.0, p[curve] * 0.01);
        double g = 1;
        switch ((int) p[shape])
        {
            case 0: g = std::pow (t, bend); break;
            case 1: g = t < 1 ? 1 : 0; break;
            case 2: g = 1 - std::pow (t, 1 / bend); break;
        }
        return 1 - p[depth] * 0.01 * (1 - g);
    }

    void prepare (double newSr) { sr = newSr; gain = -1; }

    void process (float* l, float* r, int n, const float* p, const mat::Transport& t)
    {
        const double c = mat::timeCoef (p[smooth] * 0.0005, sr), per = t.bpm / (60 * sr);
        for (int i = 0; i < n; ++i)
        {
            const double g = gainAt (p, t.ppq + i * per);
            if (gain < 0) gain = mid = g;
            // Dos polos: el borde queda redondo por ambos lados.
            mid = g + c * (mid - g); gain = mid + c * (gain - mid);
            l[i] = (float) (l[i] * gain); r[i] = (float) (r[i] * gain);
        }
        const double bar = t.ppq / 4;
        meters[0] = (float) (bar - std::floor (bar));
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double g = gainAt (p, (i + 0.5) / 16.0);
            const bool here = (int) (mat::clamp (m[0], 0, 0.999) * mat::numBars) == i;
            b[i] = { (float) (1 - std::max (0.03, g)), 1.0f, here ? 1.0f : 0.0f };
        }
    }

private:
    double sr = 48000, gain = -1, mid = 0;
};
