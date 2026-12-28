// The stress test of the boolean engine (plan 6.7). Not part of the normal test
// run: build the litevector_boolean_stress target.
//
//   litevector_boolean_stress [pairs] [first] [kind]
//
// Pair number n of a kind is always the same. Each pair is combined all four
// ways and judged twice: by winding number at sample points, and by the areas of
// the results, which must add up. The areas catch slivers too thin to sample.
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include "boolean_oracle.hpp"
#include "boolean_shapes.hpp"
#include "core/geometry/boolean/boolean.hpp"

namespace
{
using stress::Kind;

volatile std::sig_atomic_t g_kind = 0;
volatile std::sig_atomic_t g_number = 0;

void crashed(int)
{
    // Not async-signal-safe, but the process is lost anyway and the number matters.
    std::printf("CRASH: kind %d pair %d\n", static_cast<int>(g_kind), static_cast<int>(g_number));
    std::fflush(stdout);
    std::_Exit(2);
}

// The signed area inside closed paths, exact for cubics (Green's theorem).
double area(const std::vector<Path>& paths, Point origin)
{
    double twice = 0;
    auto cross = [](Point a, Point b) { return a.x * b.y - a.y * b.x; };
    for (const Path& path : paths)
        for (std::size_t i = 0; i < path.segmentCount(); ++i)
        {
            const Cubic c = path.segment(i);
            const Point p0 = c.p0 - origin, p1 = c.p1 - origin, p2 = c.p2 - origin, p3 = c.p3 - origin;
            twice += (cross(p0, p1) * 6 + cross(p0, p2) * 3 + cross(p0, p3) + cross(p1, p2) * 3 + cross(p1, p3) * 3 +
                      cross(p2, p3) * 6) /
                     10;
        }
    return std::fabs(twice) / 2;
}

struct Totals
{
    int noResult = 0;
    int wrong = 0; // at a sample point
    int areas = 0; // that do not add up
    double seconds = 0, worst = 0;
};

// What is wrong with one pair, if anything.
std::string judge(const BooleanOperand& a, const BooleanOperand& b, Totals& totals)
{
    const auto graph = boolean::buildGraph(a, b);
    const auto alone = boolean::buildGraph(a, {}), other = boolean::buildGraph({}, b);
    if (!graph || !alone || !other)
    {
        ++totals.noResult;
        return "no result";
    }
    std::optional<Bounds> box;
    for (const std::vector<Path>* set : {&a.paths, &b.paths})
        for (const Path& p : *set)
            box = unitedBounds(box, pathBounds(p));
    if (!box)
        return {};
    const Point origin{box->x0, box->y0};
    const double extent = std::max(box->width(), box->height());

    std::string problem;
    double areas[4] = {};
    double length = 0;
    for (const BooleanOp op : {BooleanOp::Unite, BooleanOp::Subtract, BooleanOp::Intersect, BooleanOp::Exclude})
    {
        const auto result = boolean::rebuild(*graph, boolean::boundary(*graph, op, a.fillRule, b.fillRule));
        areas[static_cast<int>(op)] = area(result, origin);
        for (const Path& p : result)
            for (std::size_t i = 0; i < p.segmentCount(); ++i)
                length += distance(p.segment(i).p0, p.segment(i).p3);
        if (oracle::judge(a, b, op, result, 100).wrong != 0)
        {
            ++totals.wrong;
            problem = "wrong at a point, operation " + std::to_string(static_cast<int>(op));
        }
    }
    const double onlyA = area(
        boolean::rebuild(*alone, boolean::boundary(*alone, BooleanOp::Unite, a.fillRule, a.fillRule)), origin);
    const double onlyB = area(
        boolean::rebuild(*other, boolean::boundary(*other, BooleanOp::Unite, b.fillRule, b.fillRule)), origin);
    const auto [unite, subtract, intersect, exclude] = areas;
    // A band about 1e-5 of the drawing wide along the outlines is rounding.
    const double slack = 1e-5 * extent * (length + extent);
    if (std::fabs(unite - intersect - exclude) > slack || std::fabs(subtract + intersect - onlyA) > slack ||
        std::fabs(unite + intersect - onlyA - onlyB) > slack)
    {
        ++totals.areas;
        problem = "areas do not add up";
    }
    return problem;
}

// Results used as inputs again, five times over.
std::string chain(stress::Random& r, Totals& totals)
{
    BooleanOperand sum{{stress::blob(r)}};
    for (int step = 0; step < 5; ++step)
    {
        const BooleanOperand next{{r.whole(0, 1) != 0 ? stress::blob(r) : stress::gridEllipse(r)}};
        const BooleanOp op = static_cast<BooleanOp>(r.whole(0, 3));
        const auto result = boolean::compute(sum, next, op);
        if (!result)
        {
            ++totals.noResult;
            return "no result at step " + std::to_string(step);
        }
        if (oracle::judge(sum, next, op, *result, 100).wrong != 0)
        {
            ++totals.wrong;
            return "wrong at step " + std::to_string(step);
        }
        sum = {*result};
    }
    return {};
}

// A whole number from the command line; anything else ends the run.
int number(const char* text)
{
    char* end = nullptr;
    const long value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0')
    {
        std::printf("not a number: %s\n", text);
        std::fflush(stdout);
        std::_Exit(1);
    }
    return static_cast<int>(value);
}
} // namespace

int main(int argc, char** argv)
{
    const int pairs = argc > 1 ? number(argv[1]) : 100000;
    const int first = argc > 2 ? number(argv[2]) : 0;
    const int only = argc > 3 ? number(argv[3]) : -1;
    for (const int signal : {SIGSEGV, SIGABRT, SIGFPE})
        std::signal(signal, crashed);

    constexpr int kKinds = static_cast<int>(Kind::Count) + 1; // and the chains
    if (only >= kKinds)
    {
        std::printf("kinds are 0 to %d\n", kKinds - 1);
        return 1;
    }
    Totals totals[kKinds];
    int counts[kKinds] = {};
    int failures = 0;
    for (int n = first; n < first + pairs; ++n)
    {
        // Near blobs cost a hundred times the others, so they get fewer turns.
        int kind = only >= 0 ? std::min(only, kKinds - 1) : n % kKinds;
        if (only < 0 && kind == static_cast<int>(Kind::NearBlobs) && (n / kKinds) % 20 != 0)
            kind = static_cast<int>(Kind::Blobs);
        g_kind = kind;
        g_number = n;
        stress::Random r{std::mt19937(static_cast<unsigned>(n) * 16u + static_cast<unsigned>(kind))};
        const auto start = std::chrono::steady_clock::now();
        std::string problem;
        if (kind == static_cast<int>(Kind::Count))
            problem = chain(r, totals[kind]);
        else
        {
            BooleanOperand a, b;
            stress::makePair(r, static_cast<Kind>(kind), a, b);
            problem = judge(a, b, totals[kind]);
        }
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        ++counts[kind];
        totals[kind].seconds += seconds;
        totals[kind].worst = std::max(totals[kind].worst, seconds);
        if (!problem.empty() && ++failures <= 40)
            std::printf("FAIL kind %d pair %d: %s\n", kind, n, problem.c_str());
        if (seconds > 5)
            std::printf("SLOW kind %d pair %d: %.1f s\n", kind, n, seconds);
    }
    for (int k = 0; k < kKinds; ++k)
        if (counts[k] > 0)
        {
            const char* name = k < static_cast<int>(Kind::Count) ? stress::kNames[k] : "chains";
            const Totals& t = totals[k];
            std::printf("%-15s %6d pairs, no result %d, wrong %d, areas %d, mean %.1f ms, worst %.0f ms\n", name,
                        counts[k], t.noResult, t.wrong, t.areas, t.seconds * 1000 / counts[k], t.worst * 1000);
        }
    return failures == 0 ? 0 : 1;
}
