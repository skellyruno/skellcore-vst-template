#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

namespace skellcore::presets {
// Message-thread owned snapshot. The worker reads only copied query data;
// no editor/processor pointer, audio-thread I/O, or UI callback.
class PresetIndexWorker final {
public:
    struct Query {
        juce::File root;
        juce::String wildcard, tag;
        int firstType=0, typeLimit=1, version=-1;
    };
    struct Entry {juce::File file;int type=0;};
    ~PresetIndexWorker(){if(pending)pending->cancel.store(true,std::memory_order_relaxed);if(thread.joinable())thread.join();}
    PresetIndexWorker()=default;
    PresetIndexWorker(const PresetIndexWorker&)=delete;
    PresetIndexWorker& operator=(const PresetIndexWorker&)=delete;
    bool busy()const noexcept{return pending&&!pending->done.load(std::memory_order_acquire);}
    bool hasSnapshot()const noexcept{return initialized;}
    bool limited()const noexcept{return truncated;}
    bool failed()const noexcept{return error;}
    // Only publish completed, immutable snapshots. A save completed after a
    // scan started invalidates that result so it cannot remove the new file.
    void poll(){
        if(!pending||busy())return;
        if(pending->generation==generation){
            error=pending->error;
            if(!error){entries=std::move(pending->entries);truncated=pending->truncated;initialized=true;}
        }
        pending.reset();
    }
    void request(std::vector<Query> queries){
        poll();if(busy())return;
        if(thread.joinable())thread.join();
        auto work=std::make_shared<Scan>();work->generation=generation;
        try{
            thread=std::thread([work,queries=std::move(queries)]{
                try{
                    for(const auto& q:queries){
                        if(work->cancel.load(std::memory_order_relaxed))break;
                        if(q.root==juce::File{}||q.root.isSymbolicLink())continue;
                        int files=0,banks=0;
                        auto scan=[&](const juce::File& dir){
                            for(const auto& item:juce::RangedDirectoryIterator(dir,false,q.wildcard,juce::File::findFiles|juce::File::ignoreHiddenFiles)){
                                if(work->cancel.load(std::memory_order_relaxed))break;
                                if(++files>4096){work->truncated=true;break;}
                                const auto file=item.getFile();const auto size=file.getSize();
                                if(file.isSymbolicLink()||size<=0||size>262144)continue;
                                juce::XmlDocument doc(file);auto root=doc.getDocumentElement(true);
                                if(!root||!root->hasTagName(q.tag)||(q.version>=0&&root->getIntAttribute("version",-1)!=q.version))continue;
                                const int type=q.version<0?q.firstType:root->getIntAttribute("type",-1);
                                if(type>=q.firstType&&type<q.typeLimit)work->entries.push_back({file,type});
                            }
                        };
                        scan(q.root);
                        for(const auto& item:juce::RangedDirectoryIterator(q.root,false,"*",juce::File::findDirectories|juce::File::ignoreHiddenFiles)){
                            if(work->cancel.load(std::memory_order_relaxed))break;
                            if(files>=4096||++banks>1024){work->truncated=true;break;}
                            const auto bank=item.getFile();if(!bank.isSymbolicLink())scan(bank);
                        }
                    }
                }catch(...){work->error=true;}
                work->done.store(true,std::memory_order_release);
            });
            pending=std::move(work);
        }catch(...){error=true;}
    }
    std::vector<juce::File> files(int type,const juce::File& root)const{
        std::vector<juce::File> out;
        for(const auto& e:entries)if(e.type==type)out.push_back(e.file);
        std::sort(out.begin(),out.end(),[&](const auto& a,const auto& b){return a.getRelativePathFrom(root).compareNatural(b.getRelativePathFrom(root))<0;});
        return out;
    }
    // The caller has already saved/validated this path, no filesystem read.
    void remember(const juce::File& file,int type){
        poll();++generation;
        if(std::none_of(entries.begin(),entries.end(),[&](const auto& e){return e.file==file&&e.type==type;}))entries.push_back({file,type});
    }
private:
    struct Scan {std::atomic<bool> done{false},cancel{false};std::vector<Entry> entries;unsigned generation=0;bool truncated=false,error=false;};
    std::vector<Entry> entries;
    std::shared_ptr<Scan> pending;
    std::thread thread;
    unsigned generation=0;
    bool initialized=false,truncated=false,error=false;
};
} // namespace skellcore::presets
