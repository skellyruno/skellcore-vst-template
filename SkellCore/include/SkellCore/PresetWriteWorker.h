#pragma once
#include <SkellCore/PresetWorkflow.h>
#include <atomic>
#include <mutex>
#include <thread>

namespace skellcore::presets {
// One outstanding write per processor. Submission and destruction belong to
// the non-realtime owner; the worker only sees immutable text and path inputs.
// No editor pointer, host calls, detached thread, or queued UI callback.
class PresetWriteWorker final {
public:
    struct Completion {
        std::atomic<bool> done{false};
        juce::File file; // read only after ready() returns true
        bool ready() const noexcept {return done.load(std::memory_order_acquire);}
    };
    using Ticket=std::shared_ptr<Completion>;
    PresetWriteWorker()=default;
    ~PresetWriteWorker(){if(thread.joinable())thread.join();}
    PresetWriteWorker(const PresetWriteWorker&)=delete;
    PresetWriteWorker& operator=(const PresetWriteWorker&)=delete;
    bool busy() const noexcept {return active&&!active->ready();}
    // Empty ticket means busy, invalid snapshot, or thread creation failure.
    Ticket submit(juce::File root,juce::String name,juce::String extension,
                  juce::String bank,juce::String snapshot){
        if(busy()||snapshot.isEmpty())return {};
        if(thread.joinable())thread.join();
        auto result=std::make_shared<Completion>();
        try{
            thread=std::thread([result,root,name,extension,bank,snapshot]{
                // Serialize name selection and writing across instances in
                // this module. Never acquire this lock from the message or
                // audio threads. External-process collisions are not reserved.
                try{
                    static std::mutex writes;
                    const std::lock_guard<std::mutex> lock(writes);
                    const auto file=namedSaveTarget(root,name,extension,bank);
                    if(file!=juce::File{}&&!file.exists()&&!file.isSymbolicLink()&&file.replaceWithText(snapshot))result->file=file;
                }catch(...){ /* Report a failed save, not an abandoned UI state. */ }
                result->done.store(true,std::memory_order_release);
            });
        }catch(...){return {};}
        active=result;return result;
    }
private:
    Ticket active;
    std::thread thread;
};
} // namespace skellcore::presets
