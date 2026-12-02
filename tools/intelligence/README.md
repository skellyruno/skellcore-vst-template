# Skell Intelligence v1 — experimental offline planner

Original implementation, no upstream Vibe Sound Pro source or assets. The upstream README states MIT but there is no LICENSE file, so reuse is architectural only. No network, third-party SDK, API key or audio-thread dependency. Node 18+ is an optional development/worker runtime, not a shipped plugin requirement.

## Run
- `node tools/intelligence/cli.mjs test`
- `node tools/intelligence/cli.mjs catalog /path/to/skell-preset-vst/Source/chain/EffectRegistry.h`
- `node tools/intelligence/cli.mjs plan request.json`
- `node tools/intelligence/cli.mjs analyze pcm.json`
- `node tools/intelligence/cli.mjs compare paired-render-metadata.json`
- `node tools/intelligence/cli.mjs validate parameter-patch.json`

Plan input: {prompt, catalog, profile?, maxCandidates?, feedback?}. Catalog items are {id,name,capabilities,available,verified,native?,parameters?}; verified here means the consumer confirmed the registry identity, NOT runtime hosting or DSP validation. The Preset adapter checks 15 exact names and stable IDs against the current header. It is an offline catalog, not a scanner or host. Generated stages are drafts with empty parameters: never infer automation IDs, ranges, defaults or units. A consumer must supply real descriptors {id,min,max,default}, validate a patch, render and preview before applying. Feedback is explicit caller-supplied per-effect preference, bounded to [-1,1]; no private data persistence. Profiles are caller-selected capability lists, not claims about a real artist's chain. Prompt parsing is deterministic English keywords, not an LLM.

Analyze accepts short arrays of normalized PCM samples, optionally a second channel; diagnostics are RMS, sample peak, crest, side energy fraction and normalized first difference. This is not LUFS, true peak, spectral analysis or perceptual matching. Compare requires identical sourceId, stage, sampleRate, frames and offset; caller must establish actual source identity and alignment. Headroom compensation uses sample peak, not true peak. Loss is a coarse diagnostic only, not a match percentage or evidence of better sound. Silent/invalid/unpaired inputs fail closed. Render the real effects externally; use the existing Sound Match fitter and independent listening rather than this loss alone.

## Integration contract
Preset: map the stable slot ID through the current EffectRegistry and actual parameter descriptors. Apply only after explicit preview/accept, using the existing state transaction, with undo and saved-state compatibility tests. No changes to factory IDs, automation, DSP, UI or states in this milestone.
Sound Match: use draft chains as extra challengers beside existing survivors; never overwrite winners, never commit private recordings, and reject unmatched render provenance. Keep measured audio fitness and existing metrics authoritative.
Skelliere: catalog stable module identities and descriptors; do not assume Preset IDs map to Rack.
Studio: use verified host-scanner metadata (not filename guesses), off-thread planning, explicit user preview and undo.
Forge/FL: use isolated QA automation with read-back, fail closed for missing slots and parameters; not native FL hosting. Do not report success based on UI clicks alone.
Manual knowledge: future sourced metadata with URL/version/parameter units; don't scrape or redistribute copyrighted manuals wholesale. Optional LLM must emit the same schema and be validated; local planner is default.

Verification: 24 pure JS checks executed on these function definitions in the tool runtime, plus exact current Preset registry parsing (15 mapped entries). Node CLI execution, native integration, real audio render/AB, Windows/FL/Quick4 and CI are outstanding. No claim of improved sound. No UI changes. Do not merge until independently verified.

## V2 planner
Coordinated exclusions, corrective noise/sibilance intent, explicit compressor selection, deterministic bounded beam search and maxStages (1–16). Run `node tools/intelligence/test.mjs`. 38 pure-function assertions passed in the tool runtime against the proposed source. No native rendering or approval.
