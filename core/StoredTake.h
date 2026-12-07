#pragma once

#include "V2LTypes.h"
#include <vector>

namespace v2l
{
constexpr double storedRate = 44100.0;

/** The take as kept in the project: mono, 44.1 kHz, 16-bit values, at most maxSeconds long. */
Take storeTake (const std::vector<float>& mono, double rate, double maxSeconds, HostPosition pos = {});
} // namespace v2l
