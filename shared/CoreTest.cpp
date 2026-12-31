// Pruebas comunes a todos los plugins mat.*, mas las propias de cada uno (Checks.h).
#include "Core.h"
#include MAT_CORE_HEADER
#include <cstdio>
#include <random>

using Core = MAT_CORE;
using Buf = std::vector<float>;
static int failures = 0;

static void check (bool ok, const char* what, double value)
{
    std::printf ("%s  %-56s %.3f\n", ok ? "OK   " : "FALLA", what, value);
    if (! ok) ++failures;
}
static double rmsDb (const Buf& b, size_t from = 0)
{
    double s = 0;
    for (size_t i = from; i < b.size(); ++i) s += (double) b[i] * b[i];
    return 10 * std::log10 (s / (double) (b.size() - from) + 1e-20);
}
static double peakOf (const Buf& b) { double m = 0; for (float x : b) m = std::max (m, (double) std::abs (x)); return m; }

[[maybe_unused]] static Buf sine (double sr, double hz, double dBfsPeak, double seconds = 1)
{
    Buf b ((size_t) (sr * seconds));
    for (size_t i = 0; i < b.size(); ++i) b[i] = (float) (mat::fromDb (dBfsPeak) * std::sin (2 * mat::pi * hz * (double) i / sr));
    return b;
}
// Voz de prueba a -18 dBFS RMS: silabas de E4 con pausas cortas.
static Buf voice (double sr, double seconds = 2)
{
    Buf b ((size_t) (sr * seconds));
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = (double) i / sr, syl = std::fmod (t, 0.35) / 0.35, env = std::min (1.0, std::min (syl * 12, (1 - syl) * 5));
        for (int h = 1; h < 24; ++h) b[i] += (float) (env / (h * std::sqrt ((double) h)) * std::sin (2 * mat::pi * 330 * h * t));
    }
    const double g = mat::fromDb (-18 - rmsDb (b));
    for (auto& x : b) x = (float) (x * g);
    return b;
}
static std::vector<float> defaults() { std::vector<float> v; for (auto& p : Core::params) v.push_back (p.def); return v; }

struct Result { Buf l, r; mat::Engine<Core> e; };
static Result run (Buf l, Buf r, double sr, const std::vector<float>& p, double bpm = 120)
{
    Result o { std::move (l), std::move (r), {} };
    for (size_t i = 0; i < p.size(); ++i) o.e.setParam ((int) i, p[i]);
    o.e.prepare (sr);
    double ppq = 0;
    for (size_t at = 0; at < o.l.size(); at += 480)
    {
        const int n = (int) std::min<size_t> (480, o.l.size() - at);
        o.e.process (o.l.data() + at, o.r.data() + at, n, { bpm, ppq });
        ppq += n * bpm / (60 * sr);
    }
    return o;
}
[[maybe_unused]] static double maxDiff (const Buf& a, const Buf& b) { double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, (double) std::abs (a[i] - b[i])); return m; }

// Lectura mas alta de un medidor mientras suena la senal.
[[maybe_unused]] static double topMeter (const Buf& v, double sr, const std::vector<float>& p, int meter)
{
    mat::Engine<Core> e; Buf a = v, b = v; double top = 0;
    for (size_t i = 0; i < p.size(); ++i) e.setParam ((int) i, p[i]);
    e.prepare (sr);
    for (size_t i = 0; i + 64 < v.size(); i += 64) { e.process (a.data() + i, b.data() + i, 64, {}); top = std::max (top, (double) e.core.meters[meter]); }
    return top;
}

#include "Checks.h"

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("--- %.0f Hz\n", sr);
        const Buf v = voice (sr);

        for (auto& preset : Core::presets)
        {
            const auto o = run (v, v, sr, { preset.values, preset.values + mat::count (Core::params) });
            check (peakOf (o.l) < 1.5 && peakOf (o.r) < 1.5 && rmsDb (o.l) > -60, preset.name, rmsDb (o.l));
        }

        // Extremos al azar, moviendo todo a la vez.
        std::mt19937 rng (5); std::uniform_real_distribution<float> u;
        mat::Engine<Core> e; e.prepare (sr);
        Buf l = voice (sr, 6), r = l; bool ok = true; double top = 0, ppq = 0;
        for (size_t at = 0; at + 200 <= l.size(); at += 200)
        {
            if (at % 4000 == 0)
                for (int i = 0; i < mat::count (Core::params); ++i)
                { const auto& p = Core::params[i]; e.setParam (i, p.unit == mat::Unit::choice ? std::floor (u (rng) * (p.max + 0.99f)) : p.min + (p.max - p.min) * u (rng)); }
            e.process (l.data() + at, r.data() + at, 200, { 60 + 140.0 * u (rng), ppq += 0.01 });
            for (int i = 0; i < 200; ++i) { ok &= std::isfinite (l[at + i]) && std::isfinite (r[at + i]); top = std::max (top, (double) std::max (std::abs (l[at + i]), std::abs (r[at + i]))); }
        }
        check (ok && top < 20, "estable con perillas al azar (pico)", top);

        // Al terminar la voz, la cola se apaga.
        Buf q = voice (sr, 1); q.resize ((size_t) (sr * (2 + Core::tailSeconds)));
        const auto o = run (q, q, sr, defaults());
        check (rmsDb (o.l, q.size() - (size_t) (sr * 0.5)) < -60, "la cola se apaga (dB)", rmsDb (o.l, q.size() - (size_t) (sr * 0.5)));

        bool bars = true;
        for (int k = 0; k < 200; ++k)
        {
            float p[16], m[mat::numMeters]; mat::Bar b[mat::numBars];
            for (int i = 0; i < mat::count (Core::params); ++i) { const auto& a = Core::params[i]; p[i] = a.unit == mat::Unit::choice ? std::floor (u (rng) * (a.max + 0.99f)) : a.min + (a.max - a.min) * u (rng); }
            for (auto& x : m) x = 30 * u (rng) - 5;
            Core::bars (p, m, b);
            for (auto& x : b) bars &= x.lo >= 0 && x.hi <= 1.0001f && x.lo <= x.hi && x.weight >= 0 && x.weight <= 1;
        }
        check (bars, "pantalla dentro de sus margenes", 0);
        checks (sr);
    }
    if (failures) std::printf ("\n%d pruebas fallaron\n", failures); else std::printf ("\nTodo bien\n");
    return failures ? 1 : 0;
}
