#pragma once
#include "Filters.h"
namespace fx
{
struct PinkNoise
{
    float b0 = 0, b1 = 0, b2 = 0;
    float tick (float w)
    {
        b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
        return 0.22f * (b0 + b1 + b2 + w * 0.1848f);
    }
};
struct BrownNoise { float z = 0; float tick (float w, float leak) { z += (w - z) * leak; return z / std::sqrt (leak * 0.5f + 1e-6f) * 0.8f; } };
}
