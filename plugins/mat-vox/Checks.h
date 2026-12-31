static void checks (double sr)
{
    const Buf v = voice (sr);
    auto p = defaults(); p[VoxCore::mix] = 0;
    check (maxDiff (run (v, v, sr, p).l, v) < 1e-6, "Mix en 0 = senal identica", 0);
    p = { 0, 0, 0, 0, 100, 0 };
    check (std::abs (rmsDb (run (v, v, sr, p).l) - rmsDb (v)) < 0.1, "todo en 0 = casi neutro (dB)", rmsDb (run (v, v, sr, p).l) - rmsDb (v));

    // Empareja: una voz 12 dB mas baja queda mas cerca de la fuerte.
    Buf soft = v; for (auto& x : soft) x *= 0.25f;
    p = defaults();
    const double gap = rmsDb (run (v, v, sr, p).l) - rmsDb (run (soft, soft, sr, p).l);
    check (gap < 10.5 && gap > 5, "12 dB de diferencia quedan en (dB)", gap);
    check (std::abs (rmsDb (run (v, v, sr, p).l) - rmsDb (v)) < 3, "volumen parejo con valores iniciales (dB)", rmsDb (run (v, v, sr, p).l) - rmsDb (v));

    // S Guard: una S de 7 kHz no debe crecer como crece el resto del brillo.
    Buf s = sine (sr, 7000, -14);
    auto open = p; open[VoxCore::guard] = 0;
    const double saved = rmsDb (run (s, s, sr, open).l, s.size() / 2) - rmsDb (run (s, s, sr, p).l, s.size() / 2);
    check (saved > 3, "S Guard frena una S (dB)", saved);
    const double top = topMeter (v, sr, defaults(), 0);
    check (top > 3 && top < 9, "compresion total con valores iniciales (dB)", top);
}
