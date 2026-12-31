static void checks (double sr)
{
    auto p = defaults(); p[SpaceCore::mix] = 0;
    const Buf v = voice (sr);
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-6, "Mix en 0 = senal identica", 0);

    p = defaults(); p[SpaceCore::delay] = 0; p[SpaceCore::swirl] = 0; p[SpaceCore::decay] = 2;
    Buf click ((size_t) (sr * 2.5)); click[100] = 0.9f;
    for (int mode = 0; mode < 2; ++mode)
    {
        p[SpaceCore::mode] = (float) mode;
        const auto o = run (click, click, sr, p);
        auto win = [&] (double a) { return rmsDb (Buf (o.l.begin() + (long) (a * sr), o.l.begin() + (long) ((a + 0.2) * sr))); };
        const double t60 = 60.0 / (win (0.3) - win (1.3));
        check (t60 > 0.9 && t60 < 2.6, mode ? "Plate: decay medido con perilla en 2 s" : "Brillante: decay medido con perilla en 2 s", t60);
        double same = 0, a = 0; for (size_t i = 0; i < o.l.size(); ++i) { same += o.l[i] * o.r[i]; a += 0.5 * (o.l[i] * o.l[i] + o.r[i] * o.r[i]); }
        check (std::abs (same / a) < 0.5, "cola estereo (correlacion)", same / a);
    }
    p = defaults(); p[SpaceCore::lowcut] = 300;
    const Buf low = sine (sr, 80, -12), mid = sine (sr, 1000, -12);
    const double diff = rmsDb (run (mid, mid, sr, p).l, mid.size() / 2) - rmsDb (run (low, low, sr, p).l, low.size() / 2);
    check (diff > 12, "graves fuera del envio (dB)", diff);
    const double lev = rmsDb (run (v, v, sr, defaults()).l) - rmsDb (v);
    check (lev > -14 && lev < 0, "nivel del envio respecto a la voz (dB)", lev);
}
