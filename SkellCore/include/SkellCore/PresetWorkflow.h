#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

// Shared opt-in preset UI policy for JUCE plugins. Message thread only.
// The caller retains its preset serializer, file format and destination folder.
// No shell dialog, nested blocking modal loop, or work on the audio thread.
namespace skellcore::presets {
inline std::unique_ptr<juce::FileChooser> embeddedChooser(juce::Component& parent,
    const juce::String& title,const juce::File& start,const juce::String& filter){
    return std::make_unique<juce::FileChooser>(title,start,filter,false,false,&parent);
}
// Call immediately after launchAsync; JUCE has created the child window by
// then. The caller provides the plugin palette, not a global LookAndFeel.
inline void styleEmbeddedChooser(juce::Component& parent,juce::Colour background){
    for(int i=0;i<parent.getNumChildComponents();++i)
        if(auto* dialog=dynamic_cast<juce::FileChooserDialogBox*>(parent.getChildComponent(i)))
            dialog->setBackgroundColour(background);
}
inline int chooserFlags(bool save) noexcept {
    using B=juce::FileBrowserComponent;
    return B::canSelectFiles|(save?(B::saveMode|B::warnAboutOverwriting):B::openMode);
}
inline bool reservedName(const juce::String& name){
    const auto stem=name.upToFirstOccurrenceOf(".",false,false).trimEnd().toUpperCase();
    return stem=="CON"||stem=="PRN"||stem=="AUX"||stem=="NUL"||stem=="CONIN$"||stem=="CONOUT$"
        ||((stem.startsWith("COM")||stem.startsWith("LPT"))&&stem.length()==4
            &&stem.substring(3).containsOnly(juce::String::fromUTF8("0123456789\xc2\xb9\xc2\xb2\xc2\xb3")));
}
inline bool validExtension(const juce::String& ext){
    return ext.startsWithChar('.')&&ext.length()>1&&ext.substring(1).containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
}
// Do not overwrite a file that the browser didn't show in its confirmation.
// In particular, choosing "Song" cannot silently overwrite "Song.skellrack".
inline juce::File selectedSaveTarget(const juce::File& selected,const juce::String& ext){
    if(selected==juce::File{}||!validExtension(ext)||selected.isDirectory())return {};
    if(selected.hasFileExtension(ext))return selected.isSymbolicLink()?juce::File{}:selected;
    auto adjusted=selected.withFileExtension(ext);
    return adjusted.exists()||adjusted.isSymbolicLink()?juce::File{}:adjusted;
}
// Resolve named saves in the plugin's existing managed local folder. No native
// browser required. Choose a distinct name instead of silently overwriting.
// The message-thread caller should write immediately; this is not an exclusive
// file reservation against writers in other processes.
inline juce::File namedSaveTarget(const juce::File& root,juce::String name,
    const juce::String& ext,juce::String bank={}){
    if(root==juce::File{}||!validExtension(ext))return {};
    name=name.trim();
    if(name.endsWithIgnoreCase(ext))name=name.dropLastCharacters(ext.length()).trim();
    name=juce::File::createLegalFileName(name).trim().trimCharactersAtStart(". ").trimCharactersAtEnd(". ");
    name=name.substring(0,100).trimCharactersAtEnd(". ");
    if(name.isEmpty()||reservedName(name))return {};
    bank=bank.trim();
    if(bank.isNotEmpty()&&(bank!=juce::File::createLegalFileName(bank)||bank.containsAnyOf("/\\:")
        ||bank.startsWithChar('.')||bank.endsWithChar('.')||bank.length()>80||reservedName(bank)))return {};
    if(root.isSymbolicLink()||root.createDirectory().failed())return {};
    auto dir=root;
    if(bank.isNotEmpty()){
        dir=root.getChildFile(bank);
        if(dir.isSymbolicLink()||dir.createDirectory().failed())return {};
    }
    return dir.getNonexistentChildFile(name,ext,true);
}
// The plugin owns the AlertWindow and supplies its own colours/LookAndFeel.
// The window is embedded in the editor rather than creating a separate native
// window; enterModalState + callback, never runModalLoop, is the calling pattern.
inline void prepareNamedDialog(juce::AlertWindow& dialog,juce::Component& parent,
    const juce::String& initial,bool withBank=false){
    dialog.addTextEditor("name",initial,"Name");
    if(withBank)dialog.addTextEditor("bank",{},"Bank (optional; e.g. Favorites)");
    dialog.addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));
    dialog.addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
    parent.addAndMakeVisible(dialog);
    // The AlertWindow belongs to a scaled editor; center in its local bounds,
    // not the desktop or host window. Select the default name for quick typing.
    dialog.setBounds(parent.getLocalBounds().withSizeKeepingCentre(dialog.getWidth(),dialog.getHeight()));
    if(auto* name=dialog.getTextEditor("name")){name->grabKeyboardFocus();name->selectAll();}
}
} // namespace skellcore::presets
