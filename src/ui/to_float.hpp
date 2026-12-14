#pragma once

// Geometry is double; liteui draws in float. This is the one narrowing step, so
// it happens where a number is handed to the canvas and nowhere earlier.
inline float toF(double v) { return static_cast<float>(v); }
