static void checks (double sr)
{
    const Buf v = voice (sr);
    auto dry = defaults(); dry[AdlibCore::band] = dry[AdlibCore::width] = dry[AdlibCore::pan] = dry[AdlibCore::mix] = 0;
    check (maxDiff (run (v, v, sr, dry).l, v) < 0.02, "sin efectos = voz intacta", maxDiff (run (v, v, sr, dry).l, v));

    // El primer eco cae exactamente en la figura elegida.
    Buf click ((size_t) (sr * 1.5)); click[0] = 0.5f;
    for (int k = 0; k < 4; ++k)
    {
        auto p = dry; p[AdlibCore::mix] = 100; p[AdlibCore::thr] = 100; p[AdlibCore::space] = 0; p[AdlibCore::duck] = 0; p[AdlibCore::time] = (float) k;
        const auto o = run (click, click, sr, p, 140);
        size_t best = 100; for (size_t i = 100; i < o.l.size(); ++i) if (std::abs (o.l[i]) > std::abs (o.l[best])) best = i;
        const double wanted = AdlibCore::beats[k] * 60 / 140;
        check (std::abs ((double) best / sr - wanted) < 0.001, "eco en tiempo a 140 BPM (s)", (double) best / sr);
    }
    auto p = dry; p[AdlibCore::pan] = -100;
    const auto o = run (v, v, sr, p);
    check (rmsDb (o.l) - rmsDb (o.r) > 40, "Pan al extremo izquierdo (dB)", rmsDb (o.l) - rmsDb (o.r));
    // Solo el efecto: salida con Mix menos salida sin Mix, mientras se canta.
    auto effect = [&] (float duck)
    {
        auto on = dry, off = dry; on[AdlibCore::mix] = 100; on[AdlibCore::duck] = off[AdlibCore::duck] = duck;
        Buf a = run (v, v, sr, on).l; const Buf b = run (v, v, sr, off).l;
        for (size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
        return rmsDb (a);
    };
    check (effect (0) - effect (100) > 6, "Duck baja el efecto mientras se canta (dB)", effect (0) - effect (100));
}
