// Times what the app does with a 10,000-object drawing (see docs/performance.md).
// Not a test: nothing passes or fails. Use an optimized build.
//
//   litevector_perf                 print the times
//   litevector_perf <folder>        also write big.litevector and
//                                   big-see-through.litevector there

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <sstream>
#include <string>
#include <vector>
#include "core/document/hit_test.hpp"
#include "core/document/layer_rows.hpp"
#include "core/document/snap_targets.hpp"
#include "core/ops/selection_ops.hpp"
#include "core/perf/timing_stats.hpp"
#include "core/raster/render.hpp"
#include "io/litevector_read.hpp"
#include "io/pdf/export.hpp"
#include "io/svg_export.hpp"
#include "perf/big_document.hpp"

namespace
{
using Clock = std::chrono::steady_clock;
volatile std::size_t g_used = 0; // results go here, so the work is not optimized away

double msSince(Clock::time_point from)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - from).count();
}

// Runs `work` until there are 15 times or 2 seconds have gone, at least once,
// and prints them. `per` divides each run, when one run does several of a thing.
template <class Work>
void measure(const char* name, Work work, int per = 1)
{
    std::vector<double> times;
    const auto begin = Clock::now();
    do
    {
        const auto from = Clock::now();
        g_used = g_used + work();
        times.push_back(msSince(from) / per);
    } while (times.size() < 15 && msSince(begin) < 2000);
    const perf::Summary s = perf::summarize(times);
    std::printf("%-52s %10.3f ms  (max %.3f, %zu runs)\n", name, s.median, s.max, s.count);
    std::fflush(stdout);
}

std::vector<Point> scatteredPoints(int n)
{
    std::vector<Point> out;
    unsigned seed = 1;
    const auto next = [&seed] { return (seed = seed * 1103515245u + 12345u) >> 16 & 0x7fff; };
    for (int i = 0; i < n; ++i)
    {
        const double x = next() % 1920, y = next() % 1080;
        out.push_back({x, y});
    }
    return out;
}

// One pointer move of a drag: every shape goes from where it started.
std::size_t dragStep(Drawing& d, const std::vector<NodeId>& ids, double dx)
{
    for (NodeId id : ids)
        if (const Shape* before = d.editStart(id))
        {
            Shape s = *before;
            transformShape(s, Affine::translation({dx, 0}));
            d.editShape(s);
        }
    return d.revision();
}
int run(int argc, char** argv)
{
    Drawing d = perftest::bigDrawing();
    if (argc > 1)
    {
        const std::string folder = argv[1];
        if (!litevector::save(d, folder + "/big.litevector") ||
            !litevector::save(perftest::bigDrawing(true), folder + "/big-see-through.litevector"))
        {
            std::fprintf(stderr, "could not write into %s\n", folder.c_str());
            return 1;
        }
    }
    const Document& doc = d.document();
    std::printf("%zu shapes, %zu nodes\n", d.shapes().size(), doc.nodes.size());

    std::printf("\n-- walking the tree\n");
    measure("list all shapes (done again after every edit)", [&] { return allShapes(doc).size(); });
    measure("paint steps (every canvas paint)", [&] { return paintSteps(doc).size(); });
    measure("layer rows (Layers panel, layers folded)", [&] { return layerRows(doc, {}).size(); });

    std::printf("\n-- hit testing (per click)\n");
    const std::vector<Point> points = scatteredPoints(20);
    const auto hits = [&](HitMode mode)
    {
        std::size_t n = 0;
        for (Point p : points)
            n += hitShape(d, p, 4.0, mode).value_or(0);
        return n;
    };
    measure("click on the art", [&] { return hits(HitMode::Painted); }, 20);
    measure("click on the art, outline view", [&] { return hits(HitMode::Outline); }, 20);
    measure("click on empty pasteboard (tries everything)",
            [&] { return static_cast<std::size_t>(hitShape(d, {-500, -500}, 4.0).value_or(0)); });

    std::printf("\n-- with everything selected\n");
    Selection all;
    selops::selectAll(d, all);
    measure("select all", [&] { Selection s; selops::selectAll(d, s); return s.ids().size(); });
    measure("selected shape ids", [&] { return all.shapeIds(doc).size(); });
    measure("selection box (every paint, Selection tool)",
            [&] { return static_cast<std::size_t>(selops::selectionBounds(d, all).has_value()); });
    const std::vector<NodeId> ids = all.shapeIds(doc);
    measure("snap targets (start of a drag, one shape moved)",
            [&] { return gatherSnapTargets(doc, {ids.front()}, SnapSettings{}).xs.size(); });

    std::printf("\n-- editing\n");
    double dx = 0;
    const auto drag = [&](const char* name, const std::vector<NodeId>& moved)
    {
        d.beginEdit(moved);
        measure(name, [&] { return dragStep(d, moved, dx += 1); });
        d.cancelEdit();
    };
    drag("drag step, 1 shape", {ids.front()});
    drag("drag step, 100 shapes", {ids.begin(), ids.begin() + 100});
    drag("drag step, 1000 shapes", {ids.begin(), ids.begin() + 1000});
    drag("drag step, all shapes", ids);
    measure("drag start and end, all shapes",
            [&]
            {
                d.beginEdit(ids);
                dragStep(d, ids, 1);
                const bool done = d.commitEdit();
                d.undo();
                return static_cast<std::size_t>(done);
            });

    std::printf("\n-- files (background jobs, except the copy)\n");
    measure("copy of the document (UI thread, before a save)", [&] { return d.snapshot().document.nodes.size(); });
    std::ostringstream saved;
    litevector::write(saved, d);
    const std::string text = saved.str();
    measure("write .litevector", [&] { std::ostringstream o; litevector::write(o, d); return o.str().size(); });
    measure("read .litevector", [&]
            {
                std::istringstream in(text);
                return static_cast<std::size_t>(litevector::parse(in).has_value());
            });
    measure("write SVG", [&] { return svg::toString(d).size(); });
    measure("write PDF", [&] { return pdf::toString(doc).size(); });
    measure("render PNG pixels, 1x", [&] { return raster::render(doc, {})->rgba.size(); });
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        return run(argc, argv);
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "%s\n", e.what());
    }
    catch (...)
    {
        std::fprintf(stderr, "unknown error\n");
    }
    return 1;
}
