#include <SkellCore/intelligence/MatchRegressionGate.h>
#include <array>
#include <cstdlib>
#include <limits>
#define CHECK(c) do { if (!(c)) return EXIT_FAILURE; } while (false)
using namespace skellcore::soundmatch;
int main(){
    std::array<double,7> a{{2.,1.,.5,1.,2.,1.,.5}}, b=a, tol{{.125,.125,.25,.25,.125,.25,.125}};
    auto gate=[&]{return componentRegressions(a.data(),b.data(),tol.data(),a.size());};
    CHECK(gate()==0);
    for(std::size_t i=0;i<a.size();++i){b=a;b[i]+=tol[i];CHECK(gate()==0);b[i]+=.000001;CHECK(gate()==(1u<<i));}
    b=a;b[0]=0.;b[2]=1.;b[4]=3.;CHECK(gate()==((1u<<2)|(1u<<4)));
    b=a;b[0]=std::numeric_limits<double>::infinity();CHECK(gate()==invalidMatchEvidence);
    b=a;b[0]=-1.;CHECK(gate()==invalidMatchEvidence);
    b=a;tol[0]=-1.;CHECK(gate()==invalidMatchEvidence);
    tol[0]=.125; b=a;b[1]+=.1;CHECK(gate()==0);b[1]+=.1;CHECK(gate()==2u);
    CHECK(componentRegressions(a.data(),b.data(),tol.data(),0)==invalidMatchEvidence);
    CHECK(componentRegressions(a.data(),b.data(),tol.data(),17)==invalidMatchEvidence);
    CHECK(componentRegressions(nullptr,b.data(),tol.data(),7)==invalidMatchEvidence);
    b=a;b[0]=0.;b[1]=std::numeric_limits<double>::quiet_NaN();CHECK(gate()==invalidMatchEvidence);
}
