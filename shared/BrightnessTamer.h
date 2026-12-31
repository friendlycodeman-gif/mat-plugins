#pragma once
// Domador de brillo: nucleo de audio de mat.zip, reutilizable en mat.mp3.
// C++ puro, sin JUCE, sin reservas de memoria y sin latencia.
//
// Detecta cuanto pesa la zona filosa RELATIVO a la voz completa, por eso actua
// igual en un verso suave que en un coro fuerte. Luego baja solo esa zona con
// un ecualizador dinamico, que a 0 dB de reduccion deja pasar la senal intacta.

#include <algorithm>
#include <cmath>

namespace mat
{
constexpr double pi = 3.14159265358979323846;

// Filtro de estado variable (TPT): estable aunque su frecuencia cambie en vivo.
struct Svf
{
    double g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    double bp = 0, hp = 0; // bp con ganancia 1 en el centro

    void set (double freq, double q, double sampleRate)
    {
        g  = std::tan (pi * std::min (freq, sampleRate * 0.45) / sampleRate);
        k  = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void process (double x)
    {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        bp = k * v1;
        hp = x - bp - v2;
    }

    void reset() { ic1 = ic2 = bp = hp = 0; }
};

struct TamerParams
{
    double tame    = 0.5;    // 0..1
    double focusHz = 6500;   // 3000..9000
    double airKeep = 0.7;    // 0..1
    double mix     = 1.0;    // 0..1
    bool   listen  = false;  // escuchar solo lo que se quita
};

class BrightnessTamer
{
public:
    static constexpr int    maxChannels    = 2;
    static constexpr double maxReductionDb = 16.0;

    void prepare (double newSampleRate)
    {
        sr = newSampleRate;
        for (auto& c : ch)
            c.low.set (120.0, 0.707, sr);
        envAttack   = coef (0.0008);
        envRelease  = coef (0.025);
        gainAttack  = coef (0.0010);
        gainRelease = coef (0.045);
        smoothCoef  = coef (0.020);
        reset();
    }

    void reset()
    {
        for (auto& c : ch) { c.low.reset(); c.detect.reset(); c.cut.reset(); }
        envBand = envFull = 0;
        reductionDb = 0;
        cur = target;
        updateFilters();
        counter = 0;
    }

    void setParams (const TamerParams& p) { target = p; }

    // Procesa en el mismo buffer. Devuelve la reduccion maxima del bloque en dB.
    template <typename Sample>
    double process (Sample* const* data, int numChannels, int numSamples)
    {
        const int n = std::min (numChannels, maxChannels);
        double peak = 0;

        for (int i = 0; i < numSamples; ++i)
        {
            // Los controles se suavizan para que moverlos no haga "clics".
            cur.tame    += (1 - smoothCoef) * (target.tame    - cur.tame);
            cur.focusHz += (1 - smoothCoef) * (target.focusHz - cur.focusHz);
            cur.airKeep += (1 - smoothCoef) * (target.airKeep - cur.airKeep);
            cur.mix     += (1 - smoothCoef) * (target.mix     - cur.mix);
            if (--counter <= 0) { updateFilters(); counter = 16; }

            // 1) Deteccion, enlazada en estereo para no mover la imagen.
            double band = 0, full = 0;
            for (int c = 0; c < n; ++c)
            {
                const double x = data[c][i];
                ch[c].low.process (x);
                ch[c].detect.process (x);
                band = std::max (band, ch[c].detect.bp * ch[c].detect.bp);
                full = std::max (full, ch[c].low.hp * ch[c].low.hp);
            }
            envBand = follow (envBand, band);
            envFull = follow (envFull, full);

            // 2) Reduccion segun la proporcion filo / voz.
            const double wanted = computeReduction();
            const double gc = wanted > reductionDb ? gainAttack : gainRelease;
            reductionDb = wanted + gc * (reductionDb - wanted);
            peak = std::max (peak, reductionDb);
            const double amount = 1.0 - std::pow (10.0, -reductionDb / 20.0);

            // 3) Resta solo la zona filosa. Air Keep decide cuanto aire se salva.
            for (int c = 0; c < n; ++c)
            {
                const double x = data[c][i];
                ch[c].cut.process (x);
                const double removed = amount * (ch[c].cut.bp + (1.0 - cur.airKeep) * ch[c].cut.hp);
                data[c][i] = (Sample) (target.listen ? removed : x - cur.mix * removed);
            }
        }
        return peak;
    }

    // Respuesta en dB a una frecuencia: la usa la pantalla del plugin.
    static double responseDb (double freq, double focusHz, double airKeep, double redDb)
    {
        const double g = std::pow (10.0, -redDb / 20.0);
        const double w = freq / focusHz, k = 1.0 / cutQ (airKeep);
        const double hpGain = 1.0 - (1.0 - airKeep) * (1.0 - g);
        const double reN = 1.0 - hpGain * w * w, imN = g * k * w;
        const double reD = 1.0 - w * w,          imD = k * w;
        return 10.0 * std::log10 ((reN * reN + imN * imN) / (reD * reD + imD * imD));
    }

private:
    struct Channel { Svf low, detect, cut; };

    double coef (double seconds) const { return std::exp (-1.0 / (seconds * sr)); }
    static double cutQ (double airKeep) { return 0.7 + 0.5 * airKeep; }

    double follow (double env, double in) const
    {
        const double c = in > env ? envAttack : envRelease;
        return in + c * (env - in);
    }

    void updateFilters()
    {
        for (auto& c : ch)
        {
            c.detect.set (cur.focusHz, 0.7, sr);
            c.cut.set (cur.focusHz, cutQ (cur.airKeep), sr);
        }
    }

    double computeReduction() const
    {
        if (envFull < 1.0e-6) // bajo -60 dB: silencio o ruido de sala, no tocar
            return 0;
        const double ratioDb   = 10.0 * std::log10 ((envBand + 1.0e-12) / envFull);
        const double threshold = -5.0 - 10.0 * cur.tame;
        const double over      = std::max (0.0, ratioDb - threshold);
        const double limit     = maxReductionDb * cur.tame;
        return limit > 0 ? limit * (1.0 - std::exp (-1.6 * over / limit)) : 0.0;
    }

    double sr = 48000;
    Channel ch[maxChannels];
    TamerParams target, cur;
    double envBand = 0, envFull = 0, reductionDb = 0;
    double envAttack = 0, envRelease = 0, gainAttack = 0, gainRelease = 0, smoothCoef = 0;
    int counter = 0;
};
} // namespace mat
