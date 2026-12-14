#pragma once
#include <cmath>

// A position or an offset in document units. Plain data with the few operators
// the geometry code needs; nothing here knows about shapes or the UI.
struct Point
{
    double x = 0, y = 0;
    friend constexpr bool operator==(const Point&, const Point&) = default;
};

constexpr Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
constexpr Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
constexpr Point operator*(Point a, double k) { return {a.x * k, a.y * k}; }
constexpr Point operator-(Point a) { return {-a.x, -a.y}; }

constexpr double dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
inline double length(Point a) { return std::sqrt(dot(a, a)); }
inline double distance(Point a, Point b) { return length(a - b); }
constexpr Point lerp(Point a, Point b, double t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
constexpr bool isZero(Point a) { return a.x == 0.0 && a.y == 0.0; }
