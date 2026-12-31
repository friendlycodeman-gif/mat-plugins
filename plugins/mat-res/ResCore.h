#pragma once
// mat.res: busca resonancias en 40 bandas y baja solo las que sobresalen.
// Compara cada banda con sus vecinas, asi que sigue a la voz sin fijar un umbral.
#include "Core.h"

struct ResCore
{
    enum { depth, sharp, select, attack, release, lows, highs, mix, mode, listen };
    static constexpr int bands = 40;
    static constexpr mat::Theme theme { 0xff7ce0c3, 0xff04261c, 0xffdcfff4 };
    static constexpr double tailSeconds = 0;
    static constexpr bool usesTempo = false;
    static constexpr const char* caption = "Se angosta donde está domando";
    static constexpr mat::Param params[] = {
        { "depth",   "Depth",   mat::Unit::percent, 0, 100, 35,  "Cuánto baja las resonancias" },
        { "sharp",   "Sharp",   mat::Unit::percent, 0, 100, 45,  "Más alto, cortes más angostos" },
        { "select",  "Select",  mat::Unit::percent, 0, 100, 35,  "Más alto, solo actúa en lo que sobresale mucho" },
        { "attack",  "Attack",  mat::Unit::ms, 1, 50, 5,         "Qué tan rápido reacciona" },
        { "release", "Release", mat::Unit::ms, 10, 400, 60,      "Qué tan rápido suelta" },
        { "lows",    "Lows",    mat::Unit::db, -12, 12, 3,       "Más o menos atención cerca de 166 Hz, donde retumba la proximidad" },
        { "highs",   "Highs",   mat::Unit::db, -12, 12, 0,       "Más o menos atención sobre 8 kHz" },
        { "mix",     "Mix",     mat::Unit::percent, 0, 100, 100, "Mezcla con la voz original" },
        { "mode",    "Modo",    mat::Unit::choice, 0, 1, 0,      "Suave acompaña, Duro corrige", "Suave|Duro" },
        { "listen",  "Salida",  mat::Unit::choice, 0, 1, 0,      "Lo quitado deja oír solo lo que está bajando", "Voz|Lo quitado" } };
    static constexpr mat::Preset presets[] = {
        { "Como la captura",   { 30, 46, 36, 3, 40, 4.5f, -4, 100, 0, 0 } },
        { "AT2020 filoso",     { 45, 50, 30, 3, 50, 0, 3, 100, 0, 0 } },
        { "Verso muy cerca",   { 40, 40, 30, 8, 90, 7, -2, 100, 0, 0 } },
        { "Rescate",           { 80, 60, 20, 2, 60, 3, 2, 100, 1, 0 } } };
    static constexpr mat::Tick ticks[] = { { 0, "110 Hz" }, { 0.278f, "440" }, { 0.443f, "1 kHz" }, { 0.722f, "4" }, { 0.861f, "8" }, { 1, "16 kHz" } };

    float meters[mat::numMeters] {}; // reduccion por zona, en dB

    static double freq (double i) { return 110 * std::pow (16000.0 / 110, i / (bands - 1)); }

    // Bajo 700 Hz vive la nota que cantas: ahi se exige mas antes de cortar.
    static double body (double f) { return 5 / (1 + std::pow (f / 700, 4)); }
    static double attentionAt (const float* p, double f)
    {
        const double x = std::log2 (f / 166);
        return p[lows] * std::exp (-x * x) + p[highs] / (1 + std::pow (8000 / f, 4)) - body (f);
    }

    void prepare (double newSr)
    {
        sr = newSr;
        for (int i = 0; i < bands; ++i)
        {
            for (int c = 0; c < 2; ++c) { cut[c][i].reset(); cut[c][i].set (freq (i), 5, sr); }
            detect[i].reset(); detect[i].set (freq (i), 7, sr);
            env[i] = 0; red[i] = 0; gain[i] = 1;
        }
        lastQ = 0;
    }

    void process (float* l, float* r, int n, const float* p, const mat::Transport&)
    {
        float dryL[mat::chunk], dryR[mat::chunk];
        std::copy (l, l + n, dryL); std::copy (r, r + n, dryR);

        // 1) Cuanta energia hay en cada banda.
        const double block = n / sr;
        const double ca = std::exp (-block / (p[attack] * 0.001)), cr = std::exp (-block / (p[release] * 0.001));
        const double fast = std::exp (-block / 0.004);
        double level[bands], top[bands];
        for (int i = 0; i < bands; ++i)
        {
            double sum = 0;
            for (int s = 0; s < n; ++s) { detect[i].process (0.5 * (l[s] + r[s])); sum += detect[i].bp * detect[i].bp; }
            env[i] = sum / n + (sum / n > env[i] ? fast : std::exp (-block / 0.02)) * (env[i] - sum / n);
            level[i] = 10 * std::log10 (env[i] + 1e-9);
        }

        // 2) Envolvente que une los armonicos: sin esto, cada nota pareceria una resonancia.
        std::copy (level, level + bands, top);
        for (int i = 1; i < bands; ++i)      top[i] = std::max (top[i], top[i - 1] - 3.0);
        for (int i = bands - 2; i >= 0; --i) top[i] = std::max (top[i], top[i + 1] - 3.0);

        const bool hard = p[mode] > 0.5f;
        const double thr = 0.5 + 6 * p[select] * 0.01, ratio = p[depth] * 0.01 * (hard ? 2.6 : 1.7), limit = hard ? 20 : 12;
        const double q = 3 + 6 * p[sharp] * 0.01;
        if (std::abs (q - lastQ) > 0.001) { lastQ = q; for (auto& side : cut) for (int i = 0; i < bands; ++i) side[i].set (freq (i), q, sr); }

        double step[bands];
        for (int i = 0; i < bands; ++i)
        {
            double left = 0, right = 0; int nl = 0, nr = 0;
            for (int d = 2; d <= 6; ++d)
            {
                if (i - d >= 0)    { left += top[i - d];  ++nl; }
                if (i + d < bands) { right += top[i + d]; ++nr; }
            }
            const double a = nl ? left / nl : -200, b = nr ? right / nr : -200;
            const double attention = attentionAt (p, freq (i));
            const double over = level[i] < -65 ? 0 : std::max (0.0, level[i] - std::max (a, b) + attention - thr);
            const double want = std::min (limit, ratio * over);
            red[i] = want + (want > red[i] ? ca : cr) * (red[i] - want);
            step[i] = (mat::fromDb (-red[i]) - gain[i]) / n;
        }

        // 3) Baja solo esas bandas. Una banda sin reduccion deja pasar la senal intacta.
        float* d[2] = { l, r };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bands; ++i)
            {
                double g = gain[i];
                for (int s = 0; s < n; ++s) { g += step[i]; cut[c][i].process (d[c][s]); d[c][s] = (float) (d[c][s] + (g - 1) * cut[c][i].bp); }
            }
        for (int i = 0; i < bands; ++i) gain[i] += step[i] * n;

        const double wet = p[mix] * 0.01; const bool delta = p[listen] > 0.5f;
        for (int s = 0; s < n; ++s)
        {
            l[s] = (float) (delta ? dryL[s] - l[s] : mat::lerp (dryL[s], l[s], wet));
            r[s] = (float) (delta ? dryR[s] - r[s] : mat::lerp (dryR[s], r[s], wet));
        }
        for (int m = 0; m < mat::numMeters; ++m) meters[m] = 0;
        for (int i = 0; i < bands; ++i) { auto& m = meters[i * mat::numMeters / bands]; m = std::max (m, (float) red[i]); }
    }

    static void bars (const float* p, const float* m, mat::Bar* b)
    {
        for (int i = 0; i < mat::numBars; ++i)
        {
            const double at = mat::clamp ((i + 0.5) * mat::numMeters / mat::numBars - 0.5, 0, mat::numMeters - 1);
            const int k = std::min ((int) at, mat::numMeters - 2);
            const double cutDb = std::max (0.0, mat::lerp (m[k], m[k + 1], at - k)) * p[mix] * 0.01;
            const double f = freq ((i + 0.5) * bands / mat::numBars - 0.5);
            const double attention = p[lows] == 0 && p[highs] == 0 ? 0 : attentionAt (p, f) + body (f);
            b[i] = mat::around (0.82 + 0.012 * attention - cutDb * 0.075, cutDb / 5);
        }
    }

private:
    mat::Svf detect[bands], cut[2][bands];
    double sr = 48000, env[bands] {}, red[bands] {}, gain[bands] {}, lastQ = 0;
};
