#include "AssistantAdvice.h"
#include <iostream>
#include <cstdlib>
using namespace skellcore::intelligence;
int main(){int n=0;auto check=[&](bool ok){if(!ok){std::cerr<<"failed "<<n+1<<'\n';std::exit(1);}++n;};
    check(productCatalog.size()==16);check(discoverProducts("which plugin for sibilance").at(0).id=="skell:deess");check(discoverProducts("find plugin for frequency ducking").at(0).id=="skell:spacer");check(discoverProducts("find plugin for pitch correction").at(0).id=="skell:tune");check(discoverProducts("find skell studio").at(0).id=="skell:studio");check(discoverProducts("recommend plugin").empty());check(discoverProducts("garbage").empty());check(isDiscovery(normalizeAssistant("Which plugin for sibilance?")));check(!isDiscovery("load yeat"));check(isVocalAdvice("auto mix my vocals"));
    check(discoverProducts("which plugin for sibilance?").at(0).id=="skell:deess");check(discoverProducts("find a de-esser").at(0).id=="skell:deess");check(discoverProducts("which plugin for vocals?").at(0).id=="skell:preset");check(isVocalAdvice(normalizeAssistant("How should I mix my vocals?")));
    VocalMetrics m;m.valid=true;m.rmsDb=-21;m.peakDb=-5;m.dynamicDb=18;m.correlation=.8f;m.sibilanceDb=-2;auto a=adviseVocal(m,true);check(a.valid&&a.compression&&a.deess&&!a.headroom&&!a.monoCheck);check(a.compressorThresholdDb==-18.f);check(!adviseVocal(m,false).valid);m.peakDb=0;m.correlation=-.3f;a=adviseVocal(m,true);check(a.valid&&a.headroom&&a.monoCheck);m.rmsDb=NAN;check(!adviseVocal(m,true).valid);m.rmsDb=-20;m.peakDb=-21;check(!adviseVocal(m,true).valid);m.peakDb=-2;m.dynamicDb=121;check(!adviseVocal(m,true).valid);m.valid=false;check(!adviseVocal(m,true).valid);std::cout<<n<<" native assistant assertions passed\n";
}
