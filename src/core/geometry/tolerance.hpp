#pragma once

// The tolerances of the curve arithmetic under the boolean engine, in one place.
namespace geom
{
// Two curve parameters closer than this are the same one.
inline constexpr double kSameParam = 1e-9;
// A value this small, relative to the numbers it came from, counts as zero.
inline constexpr double kRelativeZero = 1e-12;
} // namespace geom
