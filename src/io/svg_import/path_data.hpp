#pragma once
// SVG geometry as LiteVector paths: the builder and the `d` mini-language.
// Lines, cubics, quadratics and elliptical arcs all end up as anchors with
// cubic handles; a quadratic converts exactly, an arc to within 0.03%.

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>
#include "core/document/path.hpp"
#include "io/svg_import/values.hpp"

namespace svgimport
{
class PathBuilder
{
public:
    Point current() const { return current_; }

    void moveTo(Point p)
    {
        finish();
        current_ = start_ = p;
        path_.anchors.push_back({p, {}, {}, false});
    }
    void lineTo(Point p)
    {
        open();
        path_.anchors.push_back({p, {}, {}, false});
        current_ = p;
    }
    void cubicTo(Point c1, Point c2, Point p)
    {
        open();
        Anchor& from = path_.anchors.back();
        from.out = c1 - from.pos;
        path_.anchors.push_back({p, c2 - p, {}, false});
        current_ = p;
    }
    void quadTo(Point q, Point p) { cubicTo(current_ + (q - current_) * (2.0 / 3.0), p + (q - p) * (2.0 / 3.0), p); }

    // An arc as the `A` command gives it (SVG 1.1, appendix F.6).
    void arcTo(double rx, double ry, double degrees, bool large, bool sweep, Point to)
    {
        const Point from = current_;
        rx = std::fabs(rx);
        ry = std::fabs(ry);
        if (from == to)
            return;
        if (rx < 1e-12 || ry < 1e-12)
            return lineTo(to);
        const double phi = degrees * std::numbers::pi / 180.0;
        const double co = std::cos(phi), si = std::sin(phi);
        const Point half = (from - to) * 0.5;
        const Point p{co * half.x + si * half.y, -si * half.x + co * half.y};
        const double over = p.x * p.x / (rx * rx) + p.y * p.y / (ry * ry);
        if (over > 1.0) // radii too small to reach: grow them
            rx *= std::sqrt(over), ry *= std::sqrt(over);
        const double den = rx * rx * p.y * p.y + ry * ry * p.x * p.x;
        const double k = (large != sweep ? 1.0 : -1.0) * std::sqrt(std::max(0.0, (rx * rx * ry * ry - den) / den));
        const Point cp{k * rx * p.y / ry, -k * ry * p.x / rx};
        const Point mid = (from + to) * 0.5;
        const Point center{co * cp.x - si * cp.y + mid.x, si * cp.x + co * cp.y + mid.y};
        const double a0 = std::atan2((p.y - cp.y) / ry, (p.x - cp.x) / rx);
        double turn = std::atan2((-p.y - cp.y) / ry, (-p.x - cp.x) / rx) - a0;
        if (!sweep && turn > 0)
            turn -= 2 * std::numbers::pi;
        if (sweep && turn < 0)
            turn += 2 * std::numbers::pi;
        const int n = std::max(1, static_cast<int>(std::ceil(std::fabs(turn) / (std::numbers::pi / 2) - 1e-9)));
        const double step = turn / n, handle = 4.0 / 3.0 * std::tan(step / 4.0);
        auto rotate = [&](double x, double y) { return Point{co * x - si * y, si * x + co * y}; };
        double a = a0;
        for (int i = 0; i < n; ++i, a += step)
        {
            const double b = a + step;
            const Point pa = center + rotate(rx * std::cos(a), ry * std::sin(a));
            const Point pb = i + 1 == n ? to : center + rotate(rx * std::cos(b), ry * std::sin(b));
            cubicTo(pa + rotate(-rx * std::sin(a), ry * std::cos(a)) * handle,
                    pb - rotate(-rx * std::sin(b), ry * std::cos(b)) * handle, pb);
        }
    }

    void close()
    {
        if (path_.anchors.empty())
            return;
        // A last point back on the first one is the same anchor.
        if (path_.anchors.size() > 2 && distance(path_.anchors.back().pos, path_.anchors.front().pos) < 1e-6)
        {
            path_.anchors.front().in = path_.anchors.back().in;
            path_.anchors.pop_back();
        }
        path_.closed = true;
        finish();
        current_ = start_;
    }

    std::vector<Path> take()
    {
        finish();
        return std::move(done_);
    }

private:
    // Drawing after a `Z` starts again where that subpath began.
    void open()
    {
        if (path_.anchors.empty())
            path_.anchors.push_back({current_, {}, {}, false});
    }
    void finish()
    {
        if (path_.anchors.size() >= 2)
        {
            for (Anchor& a : path_.anchors)
                a.smooth = isSmooth(a);
            done_.push_back(std::move(path_));
        }
        path_ = Path{};
    }
    // Both handles there and in one line through the anchor.
    static bool isSmooth(const Anchor& a)
    {
        const double in = length(a.in), out = length(a.out);
        if (in < 1e-9 || out < 1e-9)
            return false;
        return dot(a.in, a.out) < 0 && std::fabs(a.in.x * a.out.y - a.in.y * a.out.x) <= 1e-3 * in * out;
    }

    Path path_;
    std::vector<Path> done_;
    Point current_, start_;
};

// How many numbers a command takes (the arc is read on its own).
inline int argumentCount(char command)
{
    switch (command)
    {
    case 'M':
    case 'L':
    case 'T': return 2;
    case 'H':
    case 'V': return 1;
    case 'S':
    case 'Q': return 4;
    case 'C': return 6;
    default: return 0; // Z
    }
}

// The `d` attribute. As SVG asks, an error ends the path there and what came
// before it is kept; `complete` then comes back false.
inline std::vector<Path> parsePathData(std::string_view d, bool& complete)
{
    PathBuilder b;
    Scanner in{d};
    char command = 0, previous = 0;
    Point cubicControl, quadControl;
    complete = true;
    while (!in.done())
    {
        const char c = in.s[in.i];
        if (std::string_view("MmLlHhVvCcSsQqTtAaZz").find(c) != std::string_view::npos)
            command = c, ++in.i;
        else if (command == 0 || command == 'Z' || command == 'z')
        {
            complete = false;
            break;
        }
        const bool relative = command >= 'a';
        const char up = static_cast<char>(relative ? command - 32 : command);
        if (previous == 0 && up != 'M')
        {
            complete = false;
            break;
        }
        const Point at = b.current(), base = relative ? at : Point{};
        double v[6] = {};
        auto read = [&](int from, int to)
        {
            for (int i = from; i < to; ++i)
                if (!in.number(v[i]))
                    return false;
            return true;
        };
        auto point = [&](int i) { return base + Point{v[i], v[i + 1]}; };
        bool large = false, sweep = false;
        // An arc is rx ry turn, two flags, then x y.
        const bool ok = up == 'A' ? read(0, 3) && in.flag(large) && in.flag(sweep) && read(3, 5)
                                  : read(0, argumentCount(up));
        if (!ok)
        {
            complete = false;
            break;
        }
        if (up == 'Z')
            b.close();
        else if (up == 'M')
            b.moveTo(point(0));
        else if (up == 'L')
            b.lineTo(point(0));
        else if (up == 'H')
            b.lineTo({base.x + v[0], at.y});
        else if (up == 'V')
            b.lineTo({at.x, base.y + v[0]});
        else if (up == 'C')
        {
            cubicControl = point(2);
            b.cubicTo(point(0), cubicControl, point(4));
        }
        else if (up == 'S')
        {
            const Point first = previous == 'C' || previous == 'S' ? at * 2 - cubicControl : at;
            cubicControl = point(0);
            b.cubicTo(first, cubicControl, point(2));
        }
        else if (up == 'Q')
        {
            quadControl = point(0);
            b.quadTo(quadControl, point(2));
        }
        else if (up == 'T')
        {
            quadControl = previous == 'Q' || previous == 'T' ? at * 2 - quadControl : at;
            b.quadTo(quadControl, point(0));
        }
        else // 'A'
            b.arcTo(v[0], v[1], v[2], large, sweep, point(3));
        previous = up;
        if (command == 'M') // further pairs are lines
            command = 'L';
        else if (command == 'm')
            command = 'l';
    }
    return b.take();
}
} // namespace svgimport
