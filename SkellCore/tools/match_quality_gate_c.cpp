#include <SkellCore/intelligence/MatchRegressionGate.h>
#if defined(_WIN32)
#define SKELL_MATCH_EXPORT __declspec(dllexport)
#else
#define SKELL_MATCH_EXPORT __attribute__((visibility("default")))
#endif
extern "C" SKELL_MATCH_EXPORT int skell_match_quality_abi() noexcept { return 1; }
extern "C" SKELL_MATCH_EXPORT std::uint32_t skell_match_quality_regressions(
    const double* anchor,const double* trial,const double* tolerance,std::size_t count) noexcept {
    return skellcore::soundmatch::componentRegressions(anchor,trial,tolerance,count);
}
