# Skell Intelligence V3 — plugin knowledge and Vibe interoperability
Source: https://github.com/ArkestrM/vibe-sound-pro/tree/841d3734e814a3958d7c9deb8a2a767cca1c567d. The original README declares MIT, but no separate license file was found. This compatibility adapter consumes the actual upstream scanner's JSON format without redistributing its source or its inventory paths. Tested directly against its 495-entry vst_plugins.json (blob cf4f73bd130a6cf38b6c764ec4c5b89f38c389cc): 495 discovery records, 0 duplicates, 0 rejected, zero verified. Do not load any plugin or infer instrument/effect type, capabilities, ownership or parameter units from a filename or that inventory. 
- `node tools/intelligence/knowledge_cli.mjs vibe /path/to/vibe-sound-pro/vst_plugins.json` reads output of the existing Vibe scanner.
- `moduleinfo` extracts VST3 class metadata; this does not prove host loading.
- `verify` requires matching unique class identity/version/binary digest and caller-supplied host verification plus typed descriptors. The caller is responsible for obtaining those facts from the actual scanner/host. No external plugins are loaded by this worker.
- `profiles` accepts explicit style/user/measured records; ambiguous matches return no automatic profile. No speculative artist claims.
- `manuals` validates local sourced metadata, not scraped manuals; `substitute` suggests only verified capability matches, never claims sonic equivalence.
- `plan` combines explicit profile resolution with existing offline generation.
- `test` runs 17 assertions. The same pure functions passed 17/17 in the development JS runtime. No native audio or FL host validation.
These are optional off-thread developer tools. No change to shipping plugin states, DSP or UI. External host attestations are input contracts, not cryptographic proof. Manual URLs are stored only and not fetched.
