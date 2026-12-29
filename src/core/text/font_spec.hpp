#pragma once
#include <string>

inline constexpr double kMinFontSize = 1;
inline constexpr double kMaxFontSize = 10000;

struct FontSpec
{
    std::string family; // empty = the platform's default font
    double size = 72;   // the em size, in document units
    int weight = 400;   // 100 (thin) to 900 (black); 700 is bold
    bool italic = false;

    friend bool operator==(const FontSpec&, const FontSpec&) = default;
};
