// Live Paint: planar faces, kept colors and the bucket.
namespace
{
Shape paintLine(double x0, double y0, double x1, double y1)
{
    Shape s;
    Path p;
    p.anchors = {Anchor{{x0, y0}, {}, {}, false}, Anchor{{x1, y1}, {}, {}, false}};
    s.subpaths = {p};
    s.style.fill.reset();
    return s;
}
// A 100 x 100 square cut in two by an upright line, as a Live Paint group.
struct LiveRig
{
    Drawing d;
    Selection sel;
    NodeId square, line, group = 0;
    explicit LiveRig(double x = 50, double top = -20, double bottom = 120)
        : square(d.addShape(testRect(0, 0, 100, 100))), line(d.addShape(paintLine(x, top, x, bottom)))
    {
        sel.set({square, line});
        REQUIRE(selops::makeLivePaint(d, sel));
        group = sel.ids().front();
    }
    const LivePaintResult& live() const { return *livePaintOf(d.document(), *findNode(d.document(), group)); }
    std::size_t faces() const
    {
        return static_cast<std::size_t>(std::ranges::count_if(live().regions, [](const auto& r) { return !r.edge; }));
    }
    bool paint(Point p, std::uint8_t red, bool edge = false)
    {
        const auto region = edge ? edgeAt(live(), p, 2.0) : faceAt(live(), p);
        return region && d.change([&](const Document& doc, NodeId&)
                                  { return structure::paintRegion(doc, group, *region, Paint{Rgba8{red, 0, 0, 255}}, 4.0f); });
    }
    int colorAt(Point p) const
    {
        const auto face = faceAt(live(), p, true);
        if (!face)
            return -1;
        const auto color = live().regions[*face].color;
        if (!color)
            return -1;
        return live().paint.colors[*color].paint.solid()->r;
    }
    void move(NodeId id, double dx, double dy)
    {
        Selection one;
        one.only(id);
        REQUIRE(selops::transform(d, one, Affine::translation(Point{dx, dy})));
    }
};
} // namespace

TEST_CASE("Live Paint finds the faces of crossing paths", "[livepaint]")
{
    const LiveRig r;
    CHECK(r.faces() == 2);
    CHECK_FALSE(validateDocument(r.d.document()));
}

TEST_CASE("Moving a line keeps the region colors", "[livepaint]")
{
    LiveRig r;
    REQUIRE(r.paint(Point{25, 50}, 10));
    REQUIRE(r.paint(Point{75, 50}, 20));
    r.move(r.line, 30, 0);
    CHECK(r.colorAt(Point{70, 50}) == 10);
    CHECK(r.colorAt(Point{90, 50}) == 20);
    r.move(r.line, 200, 0); // away: one face is left, and it keeps one color
    CHECK(r.faces() == 1);
    CHECK(r.colorAt(Point{50, 50}) != -1);
    r.d.undo();
    CHECK(r.colorAt(Point{90, 50}) == 20);
}

TEST_CASE("A gap setting closes regions that open ends leave", "[livepaint]")
{
    LiveRig r(50, 4, 120); // stops 4 short of the top side
    CHECK(r.faces() == 1);
    selops::setPaintGap(r.d, r.sel, 9.0f);
    CHECK(r.faces() == 2);
}

TEST_CASE("A piece inside a face is a hole in it", "[livepaint]")
{
    Drawing d;
    Selection sel;
    sel.set({d.addShape(testRect(0, 0, 100, 100)), d.addShape(testRect(30, 30, 70, 70))});
    REQUIRE(selops::makeLivePaint(d, sel));
    const LivePaintResult& live = *livePaintOf(d.document(), *findNode(d.document(), sel.ids().front()));
    const auto outer = faceAt(live, Point{10, 10}), inner = faceAt(live, Point{50, 50});
    REQUIRE((outer && inner));
    CHECK(outer != inner);
}

TEST_CASE("An edge between crossings can be stroked", "[livepaint]")
{
    LiveRig r;
    REQUIRE(r.paint(Point{50, 50}, 30, true));
    r.move(r.line, 10, 0);
    const auto edge = edgeAt(r.live(), Point{60, 50}, 2.0);
    REQUIRE(edge);
    CHECK(r.live().regions[edge.value_or(0)].color.has_value());
}

TEST_CASE("Live Paint is saved, and Expand makes plain shapes", "[livepaint][io]")
{
    LiveRig r;
    REQUIRE(r.paint(Point{25, 50}, 10));
    std::stringstream first;
    litevector::write(first, r.d);
    Drawing back;
    REQUIRE(litevector::read(first, back));
    std::stringstream second;
    litevector::write(second, back);
    CHECK(second.str() == first.str());

    const std::size_t painted = paintSteps(r.d.document()).size();
    REQUIRE(selops::expandLivePaint(r.d, r.sel));
    CHECK(paintSteps(r.d.document()).size() == painted);
    CHECK_FALSE(validateDocument(r.d.document()));
}
