static void checks (double sr)
{
    const Buf v = voice (sr);
    auto p = defaults(); p[ExeCore::mix] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-6, "Mix en 0 = senal identica", 0);

    p = { 0, 0, 110, 0, 0, 0, 100, 100 };
    const auto o = run (v, v, sr, p);
    double worst = 0; for (size_t i = 0; i < v.size(); ++i) worst = std::max (worst, (double) std::abs (0.5f * (o.l[i] + o.r[i]) - v[i]));
    check (worst < 0.05, "Wide no altera la voz en mono", worst);

    p = { 0, 0, 110, 0, 0, 100, 0, 100 };
    auto lev = [&] (double hz) { const Buf s = sine (sr, hz, -20); return rmsDb (run (s, s, sr, p).l, s.size() / 2); };
    check (lev (1200) - lev (120) > 15 && lev (1200) - lev (9000) > 12, "Radio deja solo los medios (dB)", lev (1200) - lev (9000));

    // Encrypt impone su nota: cantando otra, la energia cae en multiplos de Pitch.
    p = { 0, 100, 130, 0, 0, 0, 0, 100 };
    const auto q = run (v, v, sr, p);
    auto tone = [&] (double hz) { double a = 0, b = 0; for (size_t i = 0; i < q.l.size(); ++i) { a += q.l[i] * std::cos (2 * mat::pi * hz * (double) i / sr); b += q.l[i] * std::sin (2 * mat::pi * hz * (double) i / sr); } return 10 * std::log10 (a * a + b * b + 1e-12); };
    check (tone (390) - tone (330) > 12, "Encrypt impone la nota del robot (dB)", tone (390) - tone (330));
    check (std::abs (rmsDb (q.l) - rmsDb (v)) < 4, "Encrypt mantiene el volumen (dB)", rmsDb (q.l) - rmsDb (v));

    p = { 100, 0, 110, 0, 0, 0, 0, 100 };
    check (maxDiff (run (v, v, sr, p).l, v) > 0.05, "Stutter actua", maxDiff (run (v, v, sr, p).l, v));
    p[ExeCore::stutter] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 0.03, "todo en 0 = casi neutro", maxDiff (run (v, v, sr, p).l, v));
}
