# Shared preset workflow

Opt-in JUCE header: SkellCore/include/SkellCore/PresetWorkflow.h. Include as <SkellCore/PresetWorkflow.h>.

Normal saves should use an editor-owned AlertWindow, prepareNamedDialog, enterModalState with an asynchronous completion callback, and namedSaveTarget against the plugin's existing managed preset directory. Keep the existing serializer and extension. Never run a nested modal loop. Retain the dialog object until dismissal, protect callbacks with Component::SafePointer, and defer destruction until the callback returns.

For explicit import/export, retain an embeddedChooser in a unique_ptr, call launchAsync with chooserFlags, and styleEmbeddedChooser immediately afterward with the plugin's palette. Validate the selected path using selectedSaveTarget on save, reject an empty target, and keep full preset-format validation on import.

No filesystem work on the audio callback. These helpers do not move serialization or directory access off the message thread. Slow network/cloud folders and large preset files may still stall. Duplicate names get unique filenames; this is not an interprocess exclusive reservation. No preset format, factory program, automation ID, or DSP change is required.

## Adoption and verification

Skelliere Rack is the first consumer. The shared target regression passed in a real JUCE native editor test, including duplicate handling, Windows-reserved names, bank validation and implicit extension collisions. Embedded export cancellation and direct named saving were tested with a Linux desktop peer. Physical Windows FL Studio save-freeze retesting remains necessary.

Skell Preset's Source/ui/PresetBrowser.cpp currently uses default native chooser construction, including export without overwrite-warning flags. Migrate that path next on its own draft branch, preserving its .skellpreset format and library. Audit other plugin call sites before adopting. Vendored or pinned dependencies must be updated and each plugin rebuilt; this is not a global binary patch.

The original reported freeze affected the editor while audio continued. Native shell integration is a suspected contributor, not a proven diagnosis. No claim that all plugins are fixed.
