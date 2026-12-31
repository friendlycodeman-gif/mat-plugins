static void checks (double sr)
{
    const Buf v = voice (sr);
    auto p = defaults(); p[EchoCore::mix] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-6, "Mix en 0 = senal identica", 0);
    Buf click ((size_t) (sr * 1.6)); click[0] = 0.5f;
    for (int k = 0; k < 6; ++k)
    {
        p = defaults(); p[EchoCore::mod] = 0; p[EchoCore::time] = (float) k; p[EchoCore::highcut] = 18000; p[EchoCore::age] = 0;
        const auto o = run (click, click, sr, p, 100);
        size_t best = 100; for (size_t i = 100; i < o.l.size(); ++i) if (std::abs (o.l[i]) > std::abs (o.l[best])) best = i;
        check (std::abs ((double) best / sr - EchoCore::beats[k] * 0.6) < 0.001, "eco en tiempo a 100 BPM (s)", (double) best / sr);
    }
    p = defaults(); p[EchoCore::width] = 100; p[EchoCore::time] = 0; p[EchoCore::mod] = 0;
    const auto o = run (click, click, sr, p, 120);
    auto part = [&] (const Buf& b, double a) { return rmsDb (Buf (b.begin() + (long) ((a - 0.01) * sr), b.begin() + (long) ((a + 0.05) * sr))); };
    check (part (o.l, 0.125) > part (o.r, 0.125) + 20 && part (o.r, 0.25) > part (o.l, 0.25) + 20, "Ping-pong alterna izquierda y derecha", part (o.l, 0.125) - part (o.r, 0.125));
    // Feedback al maximo con voz continua: crece, pero no se dispara.
    p = defaults(); p[EchoCore::feedback] = 90; p[EchoCore::age] = 100; p[EchoCore::time] = 0;
    const Buf w = voice (sr, 8);
    check (peakOf (run (w, w, sr, p).l) < 1.5, "Feedback al maximo no se dispara (pico)", peakOf (run (w, w, sr, p).l));
}
