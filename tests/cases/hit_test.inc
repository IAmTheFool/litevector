// What is under a point: shapes, anchors, handles, marquee overlap.

TEST_CASE("hitShape finds the topmost shape under the point", "[hit]")
{
    Drawing d;
    const ShapeId below = d.addShape(testRect(0, 0, 100, 100));
    const ShapeId above = d.addShape(testRect(50, 50, 150, 150));
    REQUIRE(hitShape(d, {10, 10}, 1) == below);
    REQUIRE(hitShape(d, {75, 75}, 1) == above); // both: the upper one
    REQUIRE(hitShape(d, {140, 140}, 1) == above);
    REQUIRE_FALSE(hitShape(d, {300, 300}, 1).has_value());
}

TEST_CASE("hitShape: a shape with no fill is hit on its line only", "[hit]")
{
    Drawing d;
    Shape s = testRect(0, 0, 100, 100);
    s.style.fill.reset();
    s.style.strokeWidth = 4;
    const ShapeId id = d.addShape(s);
    REQUIRE_FALSE(hitShape(d, {50, 50}, 1).has_value()); // the empty middle
    REQUIRE(hitShape(d, {50, 1}, 1) == id);              // on the edge
    REQUIRE(hitShape(d, {50, -2.5f}, 1) == id);          // half the width (2) plus the tolerance (1)
    REQUIRE_FALSE(hitShape(d, {50, -3.5f}, 1).has_value());
}

TEST_CASE("hitShape: a shape with no stroke is hit inside only; with neither it is invisible", "[hit]")
{
    Drawing d;
    Shape s = testRect(0, 0, 100, 100);
    s.style.stroke.reset();
    const ShapeId id = d.addShape(s);
    REQUIRE(hitShape(d, {50, 50}, 1) == id);
    REQUIRE_FALSE(hitShape(d, {101, 50}, 1).has_value());
    Shape ghost = testRect(200, 0, 300, 100);
    ghost.style.stroke.reset();
    ghost.style.fill.reset();
    d.addShape(ghost);
    REQUIRE_FALSE(hitShape(d, {250, 50}, 5).has_value());
}

TEST_CASE("hitAnchor returns the nearest anchor in range, topmost on a tie", "[hit]")
{
    const Path p = shape::rectPath({0, 0, 10, 10});
    REQUIRE(hitAnchor(p, {10.5f, 0.5f}, 2) == 1);
    REQUIRE_FALSE(hitAnchor(p, {5, 5}, 2).has_value());
    Path stacked;
    stacked.anchors.push_back(Anchor{{5, 5}, {}, {}, false});
    stacked.anchors.push_back(Anchor{{5, 5}, {}, {}, false});
    REQUIRE(hitAnchor(stacked, {5, 5}, 1) == 1);
}

TEST_CASE("hitHandle finds handles of selected anchors only, and only ones with length", "[hit]")
{
    Drawing d;
    Shape s;
    s.path.anchors.push_back(Anchor{{0, 0}, {-10, 0}, {10, 0}, true});
    s.path.anchors.push_back(Anchor{{50, 0}, {}, {}, false});
    const ShapeId id = d.addShape(s);
    Selection sel;
    REQUIRE_FALSE(hitHandle(d, sel, {10, 0}, 2).has_value()); // anchor not selected
    sel.addAnchor({id, 0});
    const auto out = hitHandle(d, sel, {10, 0.5f}, 2);
    REQUIRE(out.has_value());
    REQUIRE(must(out).side == HandleSide::Out);
    REQUIRE(must(hitHandle(d, sel, {-10, 0}, 2)).side == HandleSide::In);
    REQUIRE_FALSE(hitHandle(d, sel, {0, 0}, 2).has_value()); // on the anchor, not a handle
    sel.addAnchor({id, 1});
    REQUIRE_FALSE(hitHandle(d, sel, {50, 0}, 2).has_value()); // a corner has no handle to grab
}

TEST_CASE("shapeTouchesBounds: outline crossing, a box inside a fill, and a box inside an empty outline", "[hit]")
{
    Shape filled = testRect(0, 0, 100, 100);
    REQUIRE(shapeTouchesBounds(filled, {90, 40, 110, 60}));  // crosses the edge
    REQUIRE(shapeTouchesBounds(filled, {40, 40, 60, 60}));   // wholly inside the fill
    REQUIRE_FALSE(shapeTouchesBounds(filled, {200, 200, 210, 210}));
    Shape hollow = filled;
    hollow.style.fill.reset();
    REQUIRE_FALSE(shapeTouchesBounds(hollow, {40, 40, 60, 60})); // only the line counts
    REQUIRE(shapeTouchesBounds(hollow, {90, 40, 110, 60}));
}
