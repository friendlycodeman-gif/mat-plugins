static void checks (double sr)
{
    const Buf v = voice (sr);
    auto level = [&] (double hz, const std::vector<float>& p)
    { const Buf s = sine (sr, hz, -30); return rmsDb (run (s, s, sr, p).l, s.size() / 2) - rmsDb (s, s.size() / 2); };
    const std::vector<float> off { 0, 0, 20, 0, 0, 0, 0, 0 };
    check (std::abs (level (1000, off)) < 0.1, "neutro con todo en 0 (dB)", level (1000, off));
    auto p = off; p[RackCore::bright] = 100;
    check (level (12000, p) > 6, "Brighten sube 12 kHz (dB)", level (12000, p));
    p = off; p[RackCore::low] = 100;
    check (level (150, p) > 5, "Low Vocal sube 150 Hz (dB)", level (150, p));
    p = off; p[RackCore::hipass] = 200;
    check (level (60, p) < -18, "Hi Pass corta 60 Hz (dB)", level (60, p));
    const double top = topMeter (v, sr, defaults(), 0), change = rmsDb (run (v, v, sr, defaults()).l) - rmsDb (v);
    check (top > 3 && top < 11, "compresion total con valores iniciales (dB)", top);
    check (std::abs (change) < 3, "volumen parejo con valores iniciales (dB)", change);
}
