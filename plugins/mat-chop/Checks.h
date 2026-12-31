static void checks (double sr)
{
    Buf dc ((size_t) (sr * 2), 0.5f);
    auto p = defaults(); p[ChopCore::depth] = 0;
    check (maxDiff (run (dc, dc, sr, p).l, dc) < 1e-6, "Depth en 0 = senal identica", 0);

    // Sidechain a negras, 120 BPM: minimo justo despues de cada golpe, lleno antes del siguiente.
    p = defaults(); p[ChopCore::depth] = 100;
    const auto o = run (dc, dc, sr, p);
    auto at = [&] (double s) { return (double) o.l[(size_t) (s * sr)] / 0.5; };
    check (at (1.012) < 0.2 && at (1.45) > 0.98, "baja en el golpe y vuelve antes del siguiente", at (1.012));

    p[ChopCore::shape] = 1; p[ChopCore::rate] = 3; p[ChopCore::length] = 50; p[ChopCore::smooth] = 1;
    const auto g = run (dc, dc, sr, p);
    int cuts = 0; for (size_t i = 1; i < g.l.size(); ++i) cuts += g.l[i - 1] >= 0.25f && g.l[i] < 0.25f;
    check (cuts == 16, "Gate a semicorcheas: 16 cortes en 4 tiempos", cuts);
    double jump = 0; for (size_t i = 1; i < g.l.size(); ++i) jump = std::max (jump, (double) std::abs (g.l[i] - g.l[i - 1]));
    check (jump < 0.05, "sin saltos bruscos (clics)", jump);
}
