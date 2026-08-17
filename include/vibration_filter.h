#pragma once

#include "acceleration_sample.h"

namespace VibrationFilter
{
void reset();
bool process(const AccelerationSample &input, AccelerationSample &output);
} // namespace VibrationFilter
