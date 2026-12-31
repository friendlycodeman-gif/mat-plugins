static void checks (double sr)
{
    const Buf v = voice (sr);
    check (maxDiff (run (v, v, sr, { -80, 0, 0 }).l, v) < 0.01, "todo en minimo = casi identica", maxDiff (run (v, v, sr, { -80, 0, 0 }).l, v));
    Buf soft = v; for (auto& x : soft) x *= 0.25f;
    auto p = defaults();
    const double gap = rmsDb (run (v, v, sr, p).l) - rmsDb (run (soft, soft, sr, p).l);
    check (gap < 9 && gap > 3, "12 dB de diferencia quedan en (dB)", gap);
    check (std::abs (rmsDb (run (v, v, sr, p).l) - rmsDb (v)) < 3, "volumen parejo con valores iniciales (dB)", rmsDb (run (v, v, sr, p).l) - rmsDb (v));
    const Buf room = sine (sr, 200, -62);
    const double quiet = rmsDb (run (room, room, sr, { -50, 0, 0 }).l, room.size() / 2) - rmsDb (room);
    check (quiet < -18, "Gate baja el ruido de pieza (dB)", quiet);
    check (std::abs (rmsDb (run (v, v, sr, { -50, 0, 0 }).l) - rmsDb (v)) < 0.3, "Gate no se come la voz (dB)", rmsDb (run (v, v, sr, { -50, 0, 0 }).l) - rmsDb (v));
}
