# TODO

## Next build
- [ ] Reset buttons, tiny and out of the way:
  - "reset band" in a corner of the band panel (selected band only)
  - "reset all" up by the graph, with an "Are you sure?" confirm

- [ ] 12 bands instead of 8 (extra audiogram frequencies: 125, 750, 1.5k, 10-12k)
- [ ] CPU trim (8 dynamic bands measured at 0.14%):
  - recompute dynamic EQ coefficients every 16 samples instead of every sample
  - skip recompute when gain change is negligible
  - detector compares in linear domain; only take log for knee/meter
  - process L/R together (SIMD)

## Queued
- [ ] Audiogram mode (needs Bob's audiogram readings, L and R)
- [ ] Polish pass: 3D knobs, Ctrl/Shift fine-adjust on knobs, spectrum analyzer behind the curve (no hidden tilt)

## Related (separate JSFX)
- [ ] Hearing-test tone generator for REAPER: 12 audiogram frequencies per ear, find-the-threshold,
      records results as an audiogram to type into the EQ
- [ ] Low-frequency limit mode: short tones 10-125 Hz, starts very quiet, hard level cap, stop button;
      warn that at low frequencies speaker/headphone distortion can create audible harmonics
