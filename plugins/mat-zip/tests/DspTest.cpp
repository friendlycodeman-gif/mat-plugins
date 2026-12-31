// Comprueba que mat.zip haga lo que promete, con senales sinteticas.
#include "BrightnessTamer.h"
#include <cstdio>
#include <random>
#include <vector>

using Buf = std::vector<float>;
static int failures = 0;

static void check (bool ok, const char* what, double value)
{
    std::printf ("%s  %-58s %.3f\n", ok ? "OK   " : "FALLA", what, value);
    if (! ok) ++failures;
}

static double rmsDb (const Buf& b, size_t from)
{
    double s = 0;
    for (size_t i = from; i < b.size(); ++i) s += (double) b[i] * b[i];
    return 10 * std::log10 (s / (double) (b.size() - from) + 1e-20);
}

// Vocal: armonicos de 330 Hz (E4) que caen ~12 dB por octava.
static Buf vowel (double sr, double gain)
{
    Buf b ((size_t) sr);
    for (size_t i = 0; i < b.size(); ++i)
        for (int h = 1; h < 24; ++h)
            b[i] += (float) (gain / (h * h) * std::sin (2 * mat::pi * 330 * h * (double) i / sr));
    return b;
}

// "S": ruido concentrado cerca de 7 kHz.
static Buf ess (double sr, double gain)
{
    std::mt19937 r (7); std::normal_distribution<double> d;
    mat::Svf f1, f2; f1.set (7000, 1.2, sr); f2.set (7000, 1.2, sr);
    Buf b ((size_t) sr);
    for (auto& s : b) { f1.process (d (r)); f2.process (f1.bp); s = (float) (gain * f2.bp); }
    return b;
}

static Buf run (const Buf& in, double sr, mat::TamerParams p, double* red = nullptr)
{
    mat::BrightnessTamer t; t.setParams (p); t.prepare (sr);
    Buf out = in; float* d[] = { out.data() };
    const double r = t.process (d, 1, (int) out.size());
    if (red) *red = r;
    return out;
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("--- %.0f Hz\n", sr);
        const size_t skip = (size_t) (sr * 0.1);
        mat::TamerParams p;

        const Buf v = vowel (sr, 0.3), sLoud = ess (sr, 0.5), sSoft = ess (sr, 0.05);
        double cutV = rmsDb (v, skip) - rmsDb (run (v, sr, p), skip);
        check (std::abs (cutV) < 0.1, "vocal casi intacta (dB)", cutV);

        double cutL = rmsDb (sLoud, skip) - rmsDb (run (sLoud, sr, p), skip);
        double cutS = rmsDb (sSoft, skip) - rmsDb (run (sSoft, sr, p), skip);
        check (cutL > 3 && cutL < 9, "S fuerte domada (dB)", cutL);
        check (std::abs (cutL - cutS) < 0.2, "misma accion en S suave y fuerte (diferencia dB)", cutL - cutS);

        auto q = p; q.tame = 0;
        const Buf off = run (sLoud, sr, q);
        double diff = 0; for (size_t i = 0; i < off.size(); ++i) diff = std::max (diff, (double) std::abs (off[i] - sLoud[i]));
        check (diff == 0, "Tame en 0 = senal identica", diff);

        q = p; q.mix = 0;
        const Buf dry = run (sLoud, sr, q);
        diff = 0; for (size_t i = 0; i < dry.size(); ++i) diff = std::max (diff, (double) std::abs (dry[i] - sLoud[i]));
        check (diff == 0, "Mix en 0 = senal identica", diff);

        q = p; q.listen = true;
        const Buf wet = run (sLoud, sr, p), lis = run (sLoud, sr, q);
        diff = 0; for (size_t i = 0; i < wet.size(); ++i) diff = std::max (diff, (double) std::abs (wet[i] + lis[i] - sLoud[i]));
        check (diff < 1e-6, "Listen + salida = original", diff);

        const double a0 = mat::BrightnessTamer::responseDb (14000, 6500, 0, 8);
        const double a1 = mat::BrightnessTamer::responseDb (14000, 6500, 1, 8);
        check (a1 - a0 > 3, "Air Keep salva aire a 14 kHz (dB)", a1 - a0);

        // Extremos y controles moviendose: nada de NaN ni picos.
        mat::BrightnessTamer t; t.prepare (sr);
        Buf x = ess (sr, 1.0); double mx = 0, in = 0; std::mt19937 r (3);
        for (float s : x) in = std::max (in, (double) std::abs (s));
        std::uniform_real_distribution<double> u;
        for (size_t i = 0; i + 64 <= x.size(); i += 64)
        {
            mat::TamerParams z; z.tame = u (r); z.focusHz = 3000 + 6000 * u (r); z.airKeep = u (r); z.mix = u (r);
            t.setParams (z); float* d[] = { x.data() + i }; t.process (d, 1, 64);
        }
        bool finite = true; for (float s : x) { finite &= std::isfinite (s); mx = std::max (mx, (double) std::abs (s)); }
        check (finite && mx < in * 1.5, "estable con perillas en movimiento (pico/entrada)", mx / in);
    }
    std::printf (failures ? "\n%d pruebas fallaron\n" : "\nTodo bien\n", failures);
    return failures ? 1 : 0;
}
