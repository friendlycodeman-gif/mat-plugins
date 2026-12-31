static void checks (double sr)
{
    auto steady = [&] (std::vector<float> p, double inDb)
    { const Buf s = sine (sr, 440, inDb); return rmsDb (run (s, s, sr, p).l, s.size() / 2) - rmsDb (s, s.size() / 2); };

    auto p = defaults(); p[FetCore::color] = 0; p[FetCore::squeeze] = 80; p[FetCore::attack] = 0.2f; p[FetCore::release] = 400;
    const double r4 = 12 / (12 + steady (p, 0) - steady (p, -12));
    p[FetCore::ratio] = 1;
    const double r8 = 12 / (12 + steady (p, 0) - steady (p, -12));
    check (r4 > 3.2 && r4 < 5, "ratio real en 4:1", r4);
    check (r8 > 6 && r8 < 10, "ratio real en 8:1", r8);

    p[FetCore::ratio] = 3;
    const double r20 = 12 / (12 + steady (p, 0) - steady (p, -12));
    check (r20 > 11, "ratio real en 20:1", r20);
    // Un golpe de graves no debe hundir la voz si Detector lo ignora.
    p = defaults(); p[FetCore::detect] = 20; const double all = topMeter (sine (sr, 60, -6), sr, p, 1);
    p[FetCore::detect] = 400; const double less = topMeter (sine (sr, 60, -6), sr, p, 1);
    check (all > less + 5, "Detector ignora graves (dB menos de compresion)", all - less);

    p = defaults(); p[FetCore::mix] = 0;
    const Buf v = voice (sr);
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-6, "Mix en 0 = senal identica", 0);

    p = defaults();
    const auto o = run (v, v, sr, p);
    const double change = rmsDb (o.l) - rmsDb (v);
    check (std::abs (change) < 3, "volumen parejo con valores iniciales (dB)", change);
    const double top = topMeter (v, sr, p, 1);
    check (top > 3 && top < 8, "compresion maxima con valores iniciales (dB)", top);
}
