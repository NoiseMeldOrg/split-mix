#pragma once

#include <algorithm>
#include <cmath>

// The Filter knob of the Amp and the Room panels, like a DJ filter (phase 3b).
//
// The parameter runs from -100 to +100. The middle (|v| < 4) is flat: no cut at all.
// Above it is a low cut, from 20 Hz up to 500 Hz. Below it is a high cut, from 20 kHz
// down to 1 kHz. Both move on a log scale, the same as `design/mockup/kit.js`
// (fSide, fAmt, filtText). The parameters, the engine and the screen all use this file.

namespace splitmix::filter
{
inline constexpr float range = 100.0f;
inline constexpr float deadZone = 4.0f;
inline constexpr float lowCutFromHz = 20.0f, lowCutToHz = 500.0f;
inline constexpr float highCutFromHz = 20000.0f, highCutToHz = 1000.0f;

// +1 for a low cut, -1 for a high cut, 0 for flat.
inline int side (float v) noexcept
{
    return std::abs (v) < deadZone ? 0 : (v > 0.0f ? 1 : -1);
}

// How far past the dead zone, 0 to 1.
inline float amount (float v) noexcept
{
    return std::clamp ((std::abs (v) - deadZone) / (range - deadZone), 0.0f, 1.0f);
}

// The low cut's corner. lowCutFromHz (20 Hz) when the knob is not on the low cut side.
inline float lowCutHz (float v) noexcept
{
    return side (v) > 0 ? lowCutFromHz * std::pow (lowCutToHz / lowCutFromHz, amount (v)) : lowCutFromHz;
}

// The high cut's corner. highCutFromHz (20 kHz) when the knob is not on the high cut side.
inline float highCutHz (float v) noexcept
{
    return side (v) < 0 ? highCutFromHz * std::pow (highCutToHz / highCutFromHz, amount (v)) : highCutFromHz;
}

// Back from a corner frequency to the knob, for text typed into a DAW.
inline float fromLowCutHz (float hz) noexcept
{
    const auto a = std::log (std::clamp (hz, lowCutFromHz, lowCutToHz) / lowCutFromHz) / std::log (lowCutToHz / lowCutFromHz);
    return deadZone + a * (range - deadZone);
}

inline float fromHighCutHz (float hz) noexcept
{
    const auto a = std::log (std::clamp (hz, highCutToHz, highCutFromHz) / highCutFromHz) / std::log (highCutToHz / highCutFromHz);
    return -(deadZone + a * (range - deadZone));
}
} // namespace splitmix::filter
