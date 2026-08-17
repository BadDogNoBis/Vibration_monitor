#include "vibration_filter.h"

namespace VibrationFilter
{
void reset()
{
    // The current LIS3DH configuration already applies its internal high-pass
    // filter. Software filter state will be initialized here once its required
    // frequency bands and rejection thresholds have been confirmed.
}

bool process(const AccelerationSample &input, AccelerationSample &output)
{
    // Preserve the existing signal path during the structural split. Keeping
    // this boundary explicit lets later filters reject a sample by returning
    // false without coupling the algorithm to the LIS3DH or Arduino APIs.
    output = input;
    return true;
}
} // namespace VibrationFilter
