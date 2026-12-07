#include <SkellCore/intelligence/MatchStressGate.h>
#include <array>
#include <cstdlib>
#define CHECK(c) do { if (!(c)) return EXIT_FAILURE; } while (false)
#include <limits>
#include <vector>
using namespace skellcore::soundmatch;
int main(){
    std::vector<float> x(8192,.2f); int created=0;
    auto factory=[&]{++created;return [](float l,float r){return std::array<float,2>{l,r};};};
    CHECK(referenceStressSafe(x.data(),x.size()/2,factory)); CHECK(created==2);
    x.back()=.5f; CHECK(!referenceStressSafe(x.data(),x.size()/2,factory));
    x.back()=.2f; auto bad=[] {return [](float,float){return std::array<float,2>{std::numeric_limits<float>::quiet_NaN(),0.f};};};
    CHECK(!referenceStressSafe(x.data(),x.size()/2,bad));
    std::atomic<bool> cancel{true};int before=created;CHECK(!referenceStressSafe(x.data(),x.size()/2,factory,&cancel));CHECK(created==before);
    CHECK(!referenceStressSafe(nullptr,0,factory));
    x.back()=std::numeric_limits<float>::infinity();CHECK(!referenceStressSafe(x.data(),x.size()/2,factory));
    x.back()=.2f;auto nonlinear=[] {return [](float l,float r){return std::array<float,2>{l> .3f?1.f:l,r};};};CHECK(!referenceStressSafe(x.data(),x.size()/2,nonlinear));
    CHECK(!referenceStressSafe(x.data(),3840002,factory));
    // A fresh renderer is required for each pass, including stress.
    auto stateful=[] {return [n=0](float l,float r) mutable {++n;return std::array<float,2>{n>4096?1.f:l,r};};};
    CHECK(referenceStressSafe(x.data(),x.size()/2,stateful));
}
