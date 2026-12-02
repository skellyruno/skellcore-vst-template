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


## Shared Quick4 verification standard

Use [the pinned repository standard](https://github.com/skellyruno/quick4/blob/e805e0724ac71ddf58d048eaf4817a8f5660dc99/docs/REPOSITORY_STANDARD.md) for plugin development. Keep SkellCore's actual editor rendering foundation; integrate Quick4 Quality.h, Scenario.h and AudioAB.h only in opt-in test targets. Do not introduce a shipping dependency on the Quick4 desktop or change existing pinned consumers. Reuse verified offline JUCE/dependencies and build caches; run real UI capture, inspect, repair and recapture, DSP A/B, state compatibility, timing and Windows host evidence. Keep production workflows and existing project rules intact. Staged rollout is not native or release approval.
