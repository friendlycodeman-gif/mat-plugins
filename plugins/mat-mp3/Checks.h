static void checks (double sr)
{
    // Con Glue y S Guard apagados se puede medir el EQ con tonos bajos.
    auto level = [&] (double hz, std::vector<float> p)
    { p[StripCore::glue] = 0; p[StripCore::guard] = 0; const Buf s = sine (sr, hz, -30); return rmsDb (run (s, s, sr, p).l, s.size() / 2) - rmsDb (s, s.size() / 2); };
    const std::vector<float> flat { 0, 0, 0, 0, 0, 0, 0 };
    check (level (40, flat) < -10, "corta el retumbe a 40 Hz (dB)", level (40, flat));
    check (std::abs (level (1000, flat)) < 0.3, "neutro en 1 kHz con todo en 0 (dB)", level (1000, flat));
    auto p = flat; p[StripCore::clean] = 100;
    check (level (300, p) < -5.5, "Clean saca cajon a 300 Hz (dB)", level (300, p));
    p[StripCore::body] = 100;
    const double keep = level (150, p) - level (300, p);
    check (keep > 5, "Body conserva el peso aunque Clean este al maximo (dB)", keep);
    p = flat; p[StripCore::crisp] = 100; const double verse = level (12000, p); p[StripCore::mode] = 1;
    check (level (12000, p) > verse + 1, "Coro abre mas aire que Verso (dB)", level (12000, p) - verse);
    const Buf v = voice (sr);
    const double change = rmsDb (run (v, v, sr, defaults()).l) - rmsDb (v);
    check (std::abs (change) < 3, "volumen parejo con valores iniciales (dB)", change);
    const double top = topMeter (v, sr, defaults(), 0);
    check (top > 3 && top < 9, "compresion total con valores iniciales (dB)", top);
}
