#pragma once
// Piezas de audio reutilizables. Sin JUCE y sin reservas de memoria al procesar.
#include "BrightnessTamer.h"
#include <vector>

namespace mat
{
inline double clamp (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double lerp (double a, double b, double t)    { return a + (b - a) * t; }
inline double fromDb (double d) { return std::pow (10.0, d / 20.0); }
inline double toDb (double g)   { return 20.0 * std::log10 (std::max (g, 1.0e-9)); }
inline double timeCoef (double seconds, double sr) { return std::exp (-1.0 / (std::max (seconds, 1.0e-5) * sr)); }

struct OnePole
{
    double c = 0, z = 0;
    void set (double f, double sr) { c = 1.0 - std::exp (-2.0 * pi * std::min (f, sr * 0.45) / sr); }
    double low (double x)  { z += c * (x - z); return z; }
    double high (double x) { return x - low (x); }
    double highShelf (double x, double gain) { const double l = low (x); return l + gain * (x - l); }
    double lowShelf (double x, double gain)  { const double l = low (x); return x + (gain - 1.0) * l; }
};

// Un polo exacto tambien en agudos (transformada bilineal), para estantes de brillo.
struct Pole
{
    double g = 0, z = 0;
    void set (double f, double sr) { const double t = std::tan (pi * std::min (f, sr * 0.45) / sr); g = t / (1 + t); }
    double low (double x)  { const double v = (x - z) * g, y = v + z; z = y + v; return y; }
    double high (double x) { return x - low (x); }
    double highShelf (double x, double gain) { const double l = low (x); return l + gain * (x - l); }
    double lowShelf (double x, double gain)  { const double l = low (x); return x + (gain - 1.0) * l; }
};

struct Bell
{
    Svf f;
    void set (double freq, double q, double sr) { f.set (freq, q, sr); }
    double run (double x, double gain) { f.process (x); return x + (gain - 1.0) * f.bp; }
};

struct HighPass { Svf f; void set (double hz, double sr, double q = 0.707) { f.set (hz, q, sr); } double run (double x) { f.process (x); return f.hp; } };
struct LowPass  { Svf f; void set (double hz, double sr, double q = 0.707) { f.set (hz, q, sr); } double run (double x) { f.process (x); return x - f.hp - f.bp; } };

// Respuesta aproximada en dB, para dibujar.
inline double bellDb (double f, double fc, double q, double dB)
{
    const double w = f / fc, a = 1 - w * w, b = w / q, g = fromDb (dB);
    return 10 * std::log10 ((a * a + g * g * b * b) / (a * a + b * b));
}
inline double highShelfDb (double f, double fc, double dB) { const double w = f / fc, g = fromDb (dB); return 10 * std::log10 ((1 + g * g * w * w) / (1 + w * w)); }
inline double lowShelfDb (double f, double fc, double dB)  { const double w = f / fc, g = fromDb (dB); return 10 * std::log10 ((g * g + w * w) / (1 + w * w)); }

// Compresor con rodilla suave y soltura que se alarga si lleva rato comprimiendo.
struct Comp
{
    double sr = 48000, threshold = 0, slope = 0, knee = 6, att = 0, rel = 0.1, gr = 0, slow = 0, slowC = 0;

    void prepare (double newSr) { sr = newSr; slowC = timeCoef (0.35, sr); gr = slow = 0; }
    void set (double thresholdDb, double ratio, double kneeDb, double attack, double release)
    { threshold = thresholdDb; slope = 1.0 - 1.0 / ratio; knee = kneeDb; att = timeCoef (attack, sr); rel = release; }

    double curve (double levelDb) const
    {
        const double over = levelDb - threshold;
        if (over <= -knee * 0.5) return 0;
        if (over >= knee * 0.5)  return slope * over;
        const double t = over + knee * 0.5;
        return slope * t * t / (2.0 * knee);
    }

    // Recibe el nivel (lineal) y devuelve la ganancia a aplicar.
    double run (double level)
    {
        const double want = curve (toDb (level));
        // La soltura usa 1/(t*sr) en vez de exp(): igual a estos tiempos y mas barato.
        const double c = want > gr ? att : 1.0 - 1.0 / (rel * (1.0 + 0.15 * slow) * sr);
        gr = want + c * (gr - want);
        slow = gr + slowC * (slow - gr);
        return fromDb (-gr);
    }
};

// Saturacion que solo toma la zona bajo 5 kHz: los armonicos nuevos caen dentro
// del rango audible y casi no hay aliasing, sin sobremuestreo ni latencia.
struct Shaper
{
    LowPass lp; OnePole dc;
    void prepare (double sr) { lp.set (5000, sr); dc.set (12, sr); lp.f.reset(); dc.z = 0; }
    double run (double x, double amount)
    {
        const double l = lp.run (x), d = 1.0 + 6.0 * amount, bias = 0.25 * amount;
        const double tb = std::tanh (bias);
        const double shaped = (std::tanh (d * l + bias) - tb) / (d * (1.0 - tb * tb));
        return x + dc.high (std::min (1.0, amount * 2.0) * (shaped - l));
    }
};

// Techo suave: transparente bajo -3 dBFS, nunca pasa de 0 dBFS.
inline double softCeil (double x)
{
    const double a = std::abs (x), k = 0.7;
    if (a <= k) return x;
    return (x < 0 ? -1 : 1) * (k + (1 - k) * std::tanh ((a - k) / (1 - k)));
}

struct Delay
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (double seconds, double sr)
    {
        int size = 16;
        while (size < seconds * sr + 8) size *= 2;
        buf.assign ((size_t) size, 0.0f); mask = size - 1; w = 0;
    }
    void push (double x) { w = (w + 1) & mask; buf[(size_t) w] = (float) x; }
    // d en muestras (minimo 1), con interpolacion cubica. d = 0 seria la ultima muestra.
    double read (double d) const
    {
        d = clamp (d, 1.0, mask - 4.0);
        const int i = (int) d; const double t = d - i;
        const double a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
    }
private:
    double at (int i) const { return buf[(size_t) ((w - i) & mask)]; }
};

struct Lfo
{
    double p = 0;
    double run (double hz, double sr) { p += hz / sr; if (p >= 1) p -= 1; return std::sin (2 * pi * p); }
};

// Reverb de 8 lineas realimentadas con difusion de entrada y leve modulacion.
class Reverb
{
public:
    struct Voicing { double size, damping, diffusion, modMs; };

    void prepare (double newSr)
    {
        sr = newSr;
        for (int i = 0; i < 8; ++i) { line[i].prepare (0.16, sr); damp[i].z = 0; lfo[i].p = i / 8.0; }
        for (auto& side : ap) for (auto& a : side) a.prepare (0.03, sr);
        size = 0;
    }

    void set (Voicing v, double decaySeconds)
    {
        static constexpr double ms[8] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.9 };
        size = size == 0 ? v.size : size + 0.02 * (v.size - size);
        for (int i = 0; i < 8; ++i)
        {
            len[i] = ms[i] * 0.001 * size * sr;
            fb[i] = std::pow (10.0, -3.0 * len[i] / (sr * std::max (0.05, decaySeconds)));
            damp[i].set (v.damping, sr);
        }
        diffusion = v.diffusion; mod = v.modMs * 0.001 * sr;
    }

    void run (double inL, double inR, double& outL, double& outR)
    {
        static constexpr double apMs[2][4] = { { 4.77, 3.59, 12.73, 9.31 }, { 5.11, 3.89, 13.21, 8.87 } };
        double in[2] = { inL, inR };
        for (int s = 0; s < 2; ++s)
            for (int j = 0; j < 4; ++j)
            {
                const double z = ap[s][j].read (apMs[s][j] * 0.001 * sr), v = in[s] - diffusion * z;
                ap[s][j].push (v);
                in[s] = z + diffusion * v;
            }
        double y[8], sum = 0;
        for (int i = 0; i < 8; ++i)
        {
            y[i] = damp[i].low (line[i].read (len[i] + mod * (1 + lfo[i].run (0.31 + 0.07 * i, sr)))) * fb[i];
            sum += y[i];
        }
        sum *= 0.25;
        for (int i = 0; i < 8; ++i) line[i].push (in[i & 1] * 0.5 + y[i] - sum + 1.0e-20);
        outL = y[0] - y[2] + y[4] - y[6] + 0.3 * (y[1] - y[5]);
        outR = y[1] - y[3] + y[5] - y[7] + 0.3 * (y[2] - y[4]);
    }

private:
    double sr = 48000, size = 0, len[8] {}, fb[8] {}, diffusion = 0.6, mod = 0;
    Delay line[8], ap[2][4]; OnePole damp[8]; Lfo lfo[8];
};

// Cambia el tono unos centesimos con dos lecturas que se cruzan.
struct MicroShift
{
    Delay d; double ph = 0;
    void prepare (double sr) { d.prepare (0.08, sr); ph = 0; }
    double run (double x, double cents, double sr)
    {
        d.push (x);
        const double window = 0.045 * sr;
        ph += (1 - std::pow (2.0, cents / 1200)) / window;
        ph -= std::floor (ph);
        const double other = ph < 0.5 ? ph + 0.5 : ph - 0.5, s = std::sin (pi * ph), g = s * s;
        return g * d.read (2 + ph * window) + (1 - g) * d.read (2 + other * window);
    }
};

// Compresor de una perilla: al subirla baja el umbral, sube el ratio y compensa el volumen.
struct Leveler
{
    Comp comp; double makeup = 1;
    void prepare (double sr) { comp.prepare (sr); }
    static void tune (Comp& c, double a) { c.set (-8 - 34 * a, 1 + 6 * std::min (1.0, a * 1.6), 10, 0.0015, 0.075); }
    void set (double a) { tune (comp, a); makeup = fromDb (0.75 * comp.curve (-12)); }
    double run (double level) { return comp.run (level) * makeup; }
};
} // namespace mat
