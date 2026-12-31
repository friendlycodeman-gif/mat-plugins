static void checks (double sr)
{
    auto level = [&] (double hz, const std::vector<float>& p)
    { const Buf s = sine (sr, hz, -30); return rmsDb (run (s, s, sr, p).l, s.size() / 2) - rmsDb (s, s.size() / 2); };
    auto p = defaults();
    check (std::abs (level (1000, p)) < 0.1 && std::abs (level (10000, p)) < 0.1, "neutro sobre el corte de graves (dB)", level (10000, p));

    // Lo que se dibuja es lo que suena, en los cuatro presets.
    double worst = 0;
    for (auto& preset : EqCore::presets)
        for (double hz : { 100.0, 300.0, 1000.0, 3000.0, 6000.0, 9000.0 })
        {
            const std::vector<float> q (preset.values, preset.values + mat::count (EqCore::params));
            // Cerca del limite digital la campana se angosta: sobre 8 kHz se acepta mas diferencia.
            const double want = EqCore::curveDb (q.data(), hz), off = std::abs (level (hz, q) - want);
            if (want > -25) worst = std::max (worst, hz > 8000 ? off - 1.5 : off);
        }
    check (worst < 1.6, "diferencia maxima entre pantalla y sonido (dB)", worst);
    const std::vector<float> ref (EqCore::presets[0].values, EqCore::presets[0].values + mat::count (EqCore::params));
    check (level (3600, ref) - level (300, ref) > 8, "captura: presencia sobre los graves (dB)", level (3600, ref) - level (300, ref));
}
