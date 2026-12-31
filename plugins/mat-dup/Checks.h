static void checks (double sr)
{
    const Buf v = voice (sr);
    auto p = defaults(); p[DupCore::level] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 0.01, "sin copias = casi identica", maxDiff (run (v, v, sr, p).l, v));
    p = defaults(); p[DupCore::dry] = 0; p[DupCore::wow] = 0; p[DupCore::voices] = 0;
    Buf click ((size_t) (sr * 0.5)); click[0] = 0.5f;
    const auto o = run (click, click, sr, p);
    size_t best = 1; for (size_t i = 1; i < o.l.size(); ++i) if (std::abs (o.l[i]) > std::abs (o.l[best])) best = i;
    check (std::abs ((double) best / sr - 0.022) < 0.0006, "la copia llega en el tiempo elegido (s)", (double) best / sr);

    // Cuanto desafina Wow al maximo: mide la frecuencia por cruces de cero.
    p[DupCore::wow] = 100; p[DupCore::time] = 40;
    const Buf s = sine (sr, 440, -12, 6); const auto w = run (s, s, sr, p);
    double last = 0, most = 0; int crossings = 0;
    for (size_t i = (size_t) sr; i < w.l.size(); ++i)
        if (w.l[i - 1] < 0 && w.l[i] >= 0)
        {
            const double at = (double) i - w.l[i] / (w.l[i] - w.l[i - 1]);
            if (++crossings % 10 == 0) { if (last > 0) most = std::max (most, std::abs (1200 * std::log2 (10 * sr / (at - last) / 440))); last = at; }
        }
    check (most > 5 && most < 35, "desafinacion maxima de Wow (centesimos)", most);
    p = defaults();
    const auto d = run (v, v, sr, p);
    check (maxDiff (d.l, d.r) > 0.02, "dos copias abren el estereo", maxDiff (d.l, d.r));
}
