#pragma once
#include <SkellCore/PresetWorkflow.h>
#include <SkellCore/PresetWriteWorker.h>

namespace skellcore::presets::tests {
// Actual JUCE File API test. All files are private, unique temporary fixtures.
inline juce::Result testTargets(){
    const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getChildFile("SkellCore-PresetWorkflow-"+juce::Uuid().toString());
    struct Cleanup {juce::File root;~Cleanup(){root.deleteRecursively();}} cleanup{root};
    const juce::String ext=".skelltest";
    if(root.createDirectory().failed())return juce::Result::fail("create fixture");
    const auto original=namedSaveTarget(root,"Voice.skelltest",ext);
    if(original!=root.getChildFile("Voice.skelltest")||!original.replaceWithText("original"))return juce::Result::fail("named file");
    const auto duplicate=namedSaveTarget(root,"Voice",ext);
    if(duplicate==juce::File{}||duplicate==original||duplicate.exists()||!duplicate.replaceWithText("copy")||original.loadFileAsString()!="original")return juce::Result::fail("duplicate protection");
    if(selectedSaveTarget(root.getChildFile("Voice"),ext)!=juce::File{})return juce::Result::fail("implicit overwrite");
    if(selectedSaveTarget(original,ext)!=original)return juce::Result::fail("explicit target");
    if(selectedSaveTarget(root.getChildFile("New"),ext)!=root.getChildFile("New.skelltest"))return juce::Result::fail("extension normalisation");
    const auto bank=namedSaveTarget(root,"Song",ext,"Favorites");
    if(bank!=root.getChildFile("Favorites/Song.skelltest")||!bank.getParentDirectory().isDirectory())return juce::Result::fail("bank");
    for(const auto* invalid:{"", ".", "...", "CON", "nul.txt", "COM1", "LPT9", "CONIN$", "CONOUT$"})
        if(namedSaveTarget(root,invalid,ext)!=juce::File{})return juce::Result::fail(juce::String("invalid name: ")+invalid);
    for(const auto* invalid:{"..", "../escape", "a/b", "a\\b", "a:", "NUL", "trailing."})
        if(namedSaveTarget(root,"Song",ext,invalid)!=juce::File{})return juce::Result::fail(juce::String("invalid bank: ")+invalid);
    if(namedSaveTarget(root,"Song","../test")!=juce::File{})return juce::Result::fail("invalid extension");
    if(selectedSaveTarget(root,ext)!=juce::File{}||selectedSaveTarget({},ext)!=juce::File{})return juce::Result::fail("invalid selection");
    // Two independent processor-owned workers may choose the same name. They
    // must save both snapshots without overwriting either; dropping an editor
    // ticket does not cancel the accepted write. Destruction joins the worker.
    PresetWriteWorker::Ticket a,b,invalid;
    {
        PresetWriteWorker left,right;
        a=left.submit(root,"Concurrent",ext,"", "snapshot A");
        b=right.submit(root,"Concurrent",ext,"", "snapshot B");
        if(!a||!b)return juce::Result::fail("worker submit");
    }
    if(!a->ready()||!b->ready()||a->file==b->file||a->file.loadFileAsString()!="snapshot A"||b->file.loadFileAsString()!="snapshot B")return juce::Result::fail("worker join/duplicate/snapshot");
    {
        PresetWriteWorker worker;
        auto dropped=worker.submit(root,"Closed editor",ext,"", "saved after close");
        if(!dropped)return juce::Result::fail("closed editor submit");
        dropped.reset();
    }
    if(root.getChildFile("Closed editor.skelltest").loadFileAsString()!="saved after close")return juce::Result::fail("dropped ticket lost save");
    {
        PresetWriteWorker worker;
        invalid=worker.submit(root,"CON",ext,"", "rejected");
        if(!invalid||worker.submit(root,"Empty",ext,"", ""))return juce::Result::fail("invalid request");
    }
    if(!invalid->ready()||invalid->file!=juce::File{})return juce::Result::fail("worker failure completion");
    return juce::Result::ok();
}
} // namespace skellcore::presets::tests
