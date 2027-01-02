// Outline Stroke: the geometry, the command, and the panel's buttons.

namespace
{
ShapeStyle stroked(float width, StrokeCap cap = StrokeCap::Butt, StrokeJoin join = StrokeJoin::Miter)
{
    ShapeStyle s;
    s.strokeWidth = width;
    s.cap = cap;
    s.join = join;
    return s;
}

bool painted(const std::vector<Path>& outline, Point p)
{
    return pathsContain(outline, ShapeFillRule::NonZero, p);
}

std::size_t anchorTotal(const std::vector<Path>& paths)
{
    std::size_t n = 0;
    for (const Path& p : paths)
        n += p.anchors.size();
    return n;
}
} // namespace

TEST_CASE("The three caps of a line", "[outline]")
{
    const std::vector<Path> line{shape::linePath({0, 0}, {100, 0})};
    const auto butt = must(stroke::outline(line, stroked(10)));
    REQUIRE(anchorCounts(butt) == Counts{4});
    REQUIRE(painted(butt, {50, 4}));
    REQUIRE_FALSE(painted(butt, {50, 6}));
    REQUIRE_FALSE(painted(butt, {102, 0}));
    const auto square = must(stroke::outline(line, stroked(10, StrokeCap::Square)));
    REQUIRE(anchorCounts(square) == Counts{4});
    REQUIRE(painted(square, {104, 4}));
    const auto round = must(stroke::outline(line, stroked(10, StrokeCap::Round)));
    REQUIRE(painted(round, {104, 0}));
    REQUIRE_FALSE(painted(round, {104, 4})); // outside the half circle
}

TEST_CASE("The three joins of a rectangle", "[outline]")
{
    const std::vector<Path> box{shape::rectPath({0, 0, 100, 60})};
    const auto miter = must(stroke::outline(box, stroked(10)));
    REQUIRE(anchorCounts(miter) == Counts{4, 4});
    REQUIRE(painted(miter, {-4, -4}));
    REQUIRE_FALSE(painted(miter, {50, 30}));
    const auto bevel = must(stroke::outline(box, stroked(10, StrokeCap::Butt, StrokeJoin::Bevel)));
    REQUIRE(anchorCounts(bevel) == Counts{4, 8});
    REQUIRE_FALSE(painted(bevel, {-4, -4}));
    const auto round = must(stroke::outline(box, stroked(10, StrokeCap::Butt, StrokeJoin::Round)));
    REQUIRE(painted(round, {-3, -3}));
    REQUIRE_FALSE(painted(round, {-4, -4}));
}

TEST_CASE("A sharp miter is cut off at the limit", "[outline]")
{
    Path spike;
    spike.anchors = {{{0, 0}, {}, {}}, {{100, 5}, {}, {}}, {{0, 10}, {}, {}}};
    ShapeStyle style = stroked(4);
    REQUIRE_FALSE(painted(must(stroke::outline({spike}, style)), {110, 5}));
    style.miterLimit = 20.0f * 2;
    REQUIRE(painted(must(stroke::outline({spike}, style)), {110, 5}));
}

TEST_CASE("Curves outline smoothly, also when wider than they bend", "[outline]")
{
    const auto ring = must(stroke::outline({shape::ellipsePath({0, 0, 100, 100})}, stroked(10)));
    REQUIRE(ring.size() == 2);
    REQUIRE(anchorTotal(ring) <= 40);
    REQUIRE(painted(ring, {50, 3}));
    REQUIRE_FALSE(painted(ring, {50, 50}));
    // Wider than the circle: a plain disc.
    const auto disc = must(stroke::outline({shape::ellipsePath({0, 0, 10, 10})}, stroked(30)));
    REQUIRE(disc.size() == 1);
    REQUIRE(painted(disc, {5, 5}));
    REQUIRE(painted(disc, {24, 5}));
    REQUIRE_FALSE(painted(disc, {26, 5}));
}

TEST_CASE("A dashed stroke outlines dash by dash", "[outline]")
{
    ShapeStyle style = stroked(4);
    style.dash = 10;
    style.gap = 5;
    const auto dashes = must(stroke::outline({shape::linePath({0, 0}, {100, 0})}, style));
    REQUIRE(dashes.size() == 7);
    REQUIRE(painted(dashes, {5, 1}));
    REQUIRE_FALSE(painted(dashes, {12, 1}));
    style.dash = 0.01f;
    style.gap = 0.01f;
    REQUIRE_FALSE(stroke::outline({shape::linePath({0, 0}, {10000, 0})}, style).has_value());
}

// With round caps and joins a stroke is exactly the points within half its width.
TEST_CASE("Random strokes outline to the points near the path", "[outline]")
{
    std::mt19937 rng(17);
    auto real = [&](double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); };
    for (int n = 0; n < 20; ++n)
    {
        Path p;
        p.closed = n % 2 != 0;
        for (int i = 0; i < 2 + n % 4; ++i)
        {
            Anchor a;
            a.pos.x = real(0, 100);
            a.pos.y = real(0, 100);
            a.out.x = real(-40, 40);
            a.out.y = real(-40, 40);
            a.in = -a.out;
            p.anchors.push_back(a);
        }
        const float width = static_cast<float>(real(2, 30));
        const auto out = must(stroke::outline({p}, stroked(width, StrokeCap::Round, StrokeJoin::Round)));
        std::vector<Point> line = flatten(p, 0.01);
        if (p.closed)
            line.push_back(line.front());
        const oracle::Polygons filled = oracle::polygons(out, 0.01);
        for (int k = 0; k < 200; ++k)
        {
            Point q;
            q.x = real(-20, 120);
            q.y = real(-20, 120);
            double nearest = 1e9;
            for (std::size_t i = 0; i + 1 < line.size(); ++i)
                nearest = std::min(nearest, bezier::distanceToSegment(q, line[i], line[i + 1]));
            if (std::fabs(nearest - static_cast<double>(width) / 2) < 0.6)
                continue;
            REQUIRE((oracle::winding(filled, q) != 0) == (nearest < static_cast<double>(width) / 2));
        }
    }
}

TEST_CASE("Outline Stroke keeps the fill and adds the outline above it", "[outline][command]")
{
    AppState s;
    const NodeId box = addBox(s, {0, 0, 100, 60});
    LineTool lineTool;
    const NodeId line = drawWith(s, lineTool, {0, 100}, {100, 100});
    s.selection.set({box, line});
    REQUIRE(editcmd::canOutlineStroke(s));
    editcmd::outlineStroke(s);
    // The box and its frame, and the line turned into a shape.
    REQUIRE(s.drawing.shapes().size() == 3);
    REQUIRE_FALSE(shapeOf(s, box).style.stroke.has_value());
    REQUIRE(shapeOf(s, box).style.fill.has_value());
    REQUIRE(s.selection.ids().size() == 2);
    for (const NodeId id : s.selection.ids())
    {
        const Shape& outline = shapeOf(s, id);
        REQUIRE(outline.style.fill.has_value());
        REQUIRE_FALSE(outline.style.stroke.has_value());
        for (const Path& p : outline.subpaths)
            REQUIRE(p.closed);
    }
    REQUIRE_FALSE(editcmd::canOutlineStroke(s));
    s.undo();
    REQUIRE(s.drawing.shapes().size() == 2);
    REQUIRE(shapeOf(s, box).style.stroke.has_value());
}

TEST_CASE("The Pathfinder panel's buttons are where it says", "[outline][ui]")
{
    using namespace pathfindergrid;
    for (int i = 0; i < kOperations; ++i)
        REQUIRE(hit(cellX(i) + kCell / 2, kHeader + 10) == i);
    for (int i = 0; i < kPathfinds; ++i)
    {
        const int column = i % 3, row = i / 3;
        REQUIRE(hit(kLeft + (static_cast<float>(column) + 0.5f) * kWide, kRowsTop + (static_cast<float>(row) + 0.5f) * kRowHeight) == kOperations + i);
    }
    REQUIRE(hit(100, kOutlineTop + 5) == kOutline);
    REQUIRE_FALSE(hit(100, 5).has_value());
    REQUIRE_FALSE(hit(1, kHeader + 10).has_value());
    REQUIRE_FALSE(hit(kWidth - 1, kHeader + 10).has_value());
}
