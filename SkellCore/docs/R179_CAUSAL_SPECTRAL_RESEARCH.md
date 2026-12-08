# R179 causal spectral finish — research only

Recovered original R153 2x11x7 coefficients privately; original centered spectral stage replays exactly. This shared C++ research prototype uses trailing causal band statistics and smoothly interpolated minimum-phase shelves. Zero extra algorithmic PDC, no runtime allocation. No reference audio or fitted coefficients in Git. Not attached to HistoricalModel, preset decoder, factory bank, or playback path. R175 serial/parallel cascade remains unrecovered.

Stage-only frozen replay on the actual R152 Passionate Full historical parent: late score 1.207521 -> 1.109554; archived centered finish 1.100580. Train 5.166810 -> 5.334681, development 4.388910 -> 4.354466; train/crest gates fail. Actual +6 dB historical dry-chain stress parent through this stage reaches -0.743262 dBTP (nominal -2.318485), failing -1 dBTP gate. No candidate promotion, no independent take, no actual importable package, no native R175 parity. This is an experimental stage in the shared Core repository, not a second production engine. Isolated rendering wall time 0.1695 s for 26.117 s audio; not a sustained callback benchmark.

Standalone exact source test: GCC C++17 -O3 -Wall -Wextra -Werror and UBSan -O2 -fsanitize=undefined -fno-sanitize-recover=all. Six rates 32/44.1/48/88.2/96/192 kHz; unity, causal prefix, reset, zero PDC, silence, finite, invalid settings and allocation checks passed. Initial warning failures corrected before final build. No host or Windows qualification. Do not connect until train/dev, peak, independent take and host gates pass.

```sh
cd SkellCore/research
g++ -std=c++17 -O3 -Wall -Wextra -Werror test_historical_spectral_finish.cpp -o spectral_test
./spectral_test
```
