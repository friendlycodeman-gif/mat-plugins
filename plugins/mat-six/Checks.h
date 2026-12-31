static void checks (double sr)
{
    const Buf v = voice (sr);
    std::vector<float> off (14, 0.0f);
    check (maxDiff (run (v, v, sr, off).l, v) < 0.01, "todo en 0 = casi identica", maxDiff (run (v, v, sr, off).l, v));
    auto level = [&] (double hz, const std::vector<float>& p)
    { const Buf s = sine (sr, hz, -30); return rmsDb (run (s, s, sr, p).l, s.size() / 2) - rmsDb (s, s.size() / 2); };
    auto p = off; p[SixCore::bass] = 100;
    check (level (85, p) > 7, "Bajos Sub sube 85 Hz (dB)", level (85, p));
    p = off; p[SixCore::treble] = 100; p[SixCore::trebleM] = 1;
    check (level (12000, p) > 6 && std::abs (level (300, p)) < 0.5, "Agudos Alto sube 12 kHz (dB)", level (12000, p));
    for (int m = 0; m < 3; ++m)
    {
        p = off; p[SixCore::squash] = 40; p[SixCore::squashM] = (float) m;
        const double top = topMeter (v, sr, p, 0), change = rmsDb (run (v, v, sr, p).l) - rmsDb (v);
        check (top > 2 && top < 11 && std::abs (change) < 3.5, m == 0 ? "Comp Suave (dB)" : m == 1 ? "Comp Punch (dB)" : "Comp Muro (dB)", top);
    }
    Buf click ((size_t) sr); click[0] = 0.5f;
    p = off; p[SixCore::delay] = 100; p[SixCore::delayM] = 1;
    const auto o = run (click, click, sr, p, 120);
    size_t best = 500; for (size_t i = 500; i < o.l.size(); ++i) if (std::abs (o.l[i]) > std::abs (o.l[best])) best = i;
    check (std::abs ((double) best / sr - 0.25) < 0.001, "delay 1/8 a tiempo a 120 BPM (s)", (double) best / sr);
    p = off; p[SixCore::pitch] = 100; p[SixCore::pitchM] = 1;
    const auto w = run (v, v, sr, p);
    check (maxDiff (w.l, w.r) > 0.02, "Doble abre el estereo", maxDiff (w.l, w.r));
}
