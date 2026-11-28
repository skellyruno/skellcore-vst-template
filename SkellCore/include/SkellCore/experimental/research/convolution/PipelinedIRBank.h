#pragma once
#include "PreparedIRBank.h"
#include "PipelinedStereoIR.h"
namespace skellcore::experimental::convolution {
using PipelinedIRBank=PreparedIRBankT<PipelinedStereoIR>;
}
