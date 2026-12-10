# SKELLY ECOSYSTEM CODING AGENT RULES 🩻

**Never make up the current appearance of a Skelly JUCE plugin.** User requests like "show the UI" require the genuine compiled current-source JUCE AudioProcessorEditor and exact commit. Do not use concept-art/image generation, a WAV audio-render utility, or a previous revision's CI screenshot. On any blocker say which dependency, source or target is missing. The standard is a *local* Quick4 actual-editor capture, not GitHub Actions screenshots.

- Primary policy: `docs/PLUGIN_QUICK4_ROLLOUT.md`.
- Shared local CMake/C++/Xvfb router: `tools/quick4_projects.py`; inspect `--list` for projects and honest verification status.
- Each wired plugin has `AGENTS.md` and `docs/LOCAL_UI_SCREENSHOTS.md` with its actual CMake target.
- Default **four** real scenes: default, control/menu, active, supported alternative theme/state; `--full` for explicit deep regression.
- Always **compile the actual C++ editor** after UI source changes and inspect PNGs; never use an old binary as evidence of a new edit.
- Local screenshot validation is **NOT** Windows VST3 build, DSP, latency, CPU, FL Studio or release validation. Keep those independent.
- Do not trigger automatic GitHub UI screenshot jobs for routine visual changes; GitHub is for version control and independent release workflows.
- Migration is incremental: Master, Mini, and Flang have been locally verified; Silence, Preset, DeEsser, Fan are wired but await proof; other plugins are backlog.

## Owner decision — unified native-first Sound Match (2026-12-07)

**One engine, one optimization, one winning preset.** This supersedes any previous workflow that creates offline-only winners and then reconstructs them in plugin DSP. Do not repeat that migration cycle.

- SkellCore is the authoritative DSP implementation. Sound Match proposes parameters, analyzes references and scores candidates; it must not implement a second production audio renderer. Skell Preset and Live Match consume the same native implementation and exact serialized preset.
- Every new release-oriented candidate must be an actual importable native preset BEFORE it is scored. Render the candidate through the existing SkellPresetAudioProcessor preview path (SkellPresetAlchemistRender --preview-preset) or an independently verified identical shared native engine. Never substitute Python, SciPy, Pedalboard or research FIR approximations as the audio renderer when the native renderer is missing. Offline analysis, parameter search, and research experiments remain allowed, but experimental audio scores are not eligible production winners.
- Use the exact same preset bytes for scoring, listening, validation, cache delivery and playback. Require pinned renderer/build and package hashes, real processor import/state/PDC parity, unchanged geometry, peak safety including +6 dB stress, component and held-out nonregression, and independent takes before promotion. No conversion or second fit after selection. If the DSP needs improvement, change the shared engine first, validate the plugin consumer, then optimize directly against that engine.
- Preserve all historical offline winners, approved anchors, preset/automation IDs, factory bank and production state. Keep a master vocal-wide ledger separating historical recorded scores, reproducible native scores and owner approval. A worse native experiment never overwrites a stronger historical benchmark. Compare retained native baselines on the same renderer/source/metric; if a baseline is missing or unsafe, record the blocker rather than replacing it. No score relabeling, fabricated validation or unqualified cache publication.
- At the beginning of EVERY Sound Match session, recover the latest Library checkpoint and Quick4 kit, read this rule and the active draft PRs: Sound Match #2, Skell Preset #102, SkellCore #55. Resume exact branch heads. Prioritize all vocal families toward 0.500, shared engine integration, independent validation and efficient native playback; do not spend another campaign fitting offline-only winners for later reconstruction.
- Keep the existing R157–R163 research as historical experiments, not a second authoritative engine. Move useful DSP into SkellCore only after testing compatibility, source provenance and actual consumer behavior. Do not merge unverified work into main or publish private audio, coefficients or models.
