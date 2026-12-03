# Shared preset workflow

Opt-in JUCE header: SkellCore/include/SkellCore/PresetWorkflow.h. Include as <SkellCore/PresetWorkflow.h>.

Normal saves should use an editor-owned AlertWindow, prepareNamedDialog, enterModalState with an asynchronous completion callback, and namedSaveTarget against the plugin's existing managed preset directory. Keep the existing serializer and extension. Never run a nested modal loop. Retain the dialog object until dismissal, protect callbacks with Component::SafePointer, and defer destruction until the callback returns.

For explicit import/export, retain an embeddedChooser in a unique_ptr, call launchAsync with chooserFlags, and styleEmbeddedChooser immediately afterward with the plugin's palette. Validate the selected path using selectedSaveTarget on save, reject an empty target, and keep full preset-format validation on import.

No filesystem work on the audio callback. Named saves can now offload filename resolution, directory creation and writing using the worker below. Serialization, import/export and menu enumeration remain caller-owned and may still stall on slow filesystems. Duplicate names get unique filenames; this is not an interprocess exclusive reservation. No preset format, factory program, automation ID, or DSP change is required.

## Adoption and verification

Skelliere Rack is the first consumer. The shared target regression passed in a real JUCE native editor test, including duplicate handling, Windows-reserved names, bank validation and implicit extension collisions. Embedded export cancellation and direct named saving were tested with a Linux desktop peer. Physical Windows FL Studio save-freeze retesting remains necessary.

Skell Preset's Source/ui/PresetBrowser.cpp currently uses default native chooser construction, including export without overwrite-warning flags. Migrate that path next on its own draft branch, preserving its .skellpreset format and library. Audit other plugin call sites before adopting. Vendored or pinned dependencies must be updated and each plugin rebuilt; this is not a global binary patch.

The original reported freeze affected the editor while audio continued. Native shell integration is a suspected contributor, not a proven diagnosis. No claim that all plugins are fixed.

## Processor-owned named-save worker

Include <SkellCore/PresetWriteWorker.h>. Own one PresetWriteWorker in the processor, not the editor. On the message thread, serialize the existing preset into an immutable String and call submit(root, name, extension, bank, snapshot). A null ticket rejects the request (busy, empty snapshot or thread creation failure). The worker serializes concurrent named writes within the loaded module and publishes completion through an atomic flag. Poll ticket->ready() on a UI timer before reading ticket->file; an empty file after completion means failure. Do not mark a preset as selected if the live state changed after capture. Avoid rebuilding an open popup or rescanning the entire library merely to insert the known saved path.

One outstanding write per processor, no editor pointers or detached jobs. Dropping a UI ticket does not cancel the accepted operation. Processor destruction joins the worker; removing the entire plugin during stalled I/O can still wait for the write. External-process filename collisions are not exclusively reserved. Use local managed folders; imports, exports, initial folder lookup and menu scans are not made asynchronous by this API.

Native consumer regression passed two concurrent same-name saves, immutable snapshot contents, dropped-ticket completion, invalid input and worker destruction. The actual Skelliere managed-save desktop-peer regression also passed. Physical FL Studio freeze retesting and independent adoption by other plugins remain necessary.

## Asynchronous local library index

Own PresetIndexWorker alongside PresetWriteWorker in the processor. Request a scan with copied root, wildcard, XML tag, type range and optional version. Poll on the message thread and construct each menu from a fixed completed snapshot; never change item IDs while its popup is open. A first open can show a scanning notice, and reopening after the worker finishes reveals newly discovered external files. Call remember with a successful named save and its original effect type to make it immediately discoverable. Scan generations prevent earlier results from removing newly saved files. Actual load must still validate file contents. Scans bound each query to 4096 files, 1024 one-level bank folders and 256 KiB per preset; symbolic links are skipped. Report truncation. This is not a general recursive filesystem index. Worker cancellation is cooperative and processor destruction joins an outstanding scan; stalled filesystem calls can still delay teardown. No audio-thread use.
