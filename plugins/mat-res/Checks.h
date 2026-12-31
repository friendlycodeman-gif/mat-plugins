static void checks (double sr)
{
    const Buf v = voice (sr);
    auto p = defaults(); p[ResCore::mix] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-6, "Mix en 0 = senal identica", 0);
    p = defaults(); p[ResCore::depth] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-5, "Depth en 0 = senal identica", maxDiff (run (v, v, sr, p).l, v));

    // Ruido parejo con una resonancia de 14 dB en 3 kHz: debe bajar esa y no el resto.
    std::mt19937 rng (4); std::normal_distribution<double> nd;
    Buf flat ((size_t) (sr * 2)), ringy = flat; mat::Bell bell; bell.set (3000, 8, sr);
    for (size_t i = 0; i < flat.size(); ++i) { const double x = 0.03 * nd (rng); flat[i] = (float) x; ringy[i] = (float) bell.run (x, mat::fromDb (14)); }
    auto band = [&] (const Buf& b, double hz) { mat::Svf f; f.set (hz, 8, sr); Buf o = b; for (auto& x : o) { f.process (x); x = (float) f.bp; } return rmsDb (o, o.size() / 4); };
    p = defaults(); p[ResCore::depth] = 70; p[ResCore::lows] = 0;
    const Buf fixed = run (ringy, ringy, sr, p).l;
    const double drop = band (ringy, 3000) - band (fixed, 3000), rest = band (ringy, 1000) - band (fixed, 1000);
    check (drop > 4.5, "resonancia de 3 kHz baja (dB)", drop);
    check (rest < 1.5, "1 kHz casi no cambia (dB)", rest);
    const Buf calm = run (flat, flat, sr, p).l;
    check (rmsDb (flat) - rmsDb (calm) < 1.5, "ruido parejo casi intacto (dB)", rmsDb (flat) - rmsDb (calm));

    // Una voz sana no pierde cuerpo con los valores iniciales.
    const double lost = rmsDb (v) - rmsDb (run (v, v, sr, defaults()).l);
    check (lost < 2.5, "la voz conserva su cuerpo (dB perdidos)", lost);

    p = defaults(); p[ResCore::listen] = 1;
    const Buf wet = run (v, v, sr, defaults()).l, delta = run (v, v, sr, p).l;
    double worst = 0; for (size_t i = 0; i < v.size(); ++i) worst = std::max (worst, (double) std::abs (wet[i] + delta[i] - v[i]));
    check (worst < 1e-5, "voz + lo quitado = original", worst);
}
