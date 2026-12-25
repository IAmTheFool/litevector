// Compound shapes: one shape made of several paths (a donut, the letter O).

namespace
{
const Bounds kOuter{0, 0, 100, 100};
const Bounds kHole{25, 25, 75, 75};

Path reversed(Path p)
{
    std::reverse(p.anchors.begin(), p.anchors.end());
    return p;
}
} // namespace

TEST_CASE("windingNumber counts how often a path winds round a point", "[compound][geometry]")
{
    const Path square = shape::rectPath(kOuter);
    REQUIRE(std::abs(windingNumber(square, {50, 50})) == 1);
    REQUIRE(windingNumber(square, {150, 50}) == 0);
    REQUIRE(windingNumber(reversed(square), {50, 50}) == -windingNumber(square, {50, 50}));
    REQUIRE(windingNumber(shape::linePath({0, 0}, {10, 10}), {5, 5}) == 0); // two points enclose nothing
}

TEST_CASE("pathsContain: even-odd always cuts the hole, non-zero only when the inner path runs the other way", "[compound][geometry]")
{
    const Path outer = shape::rectPath(kOuter), inner = shape::rectPath(kHole);
    const std::vector<Path> same{outer, inner}, opposite{outer, reversed(inner)};
    const Point ring{10, 50}, hole{50, 50}, outside{150, 50};
    for (const auto& paths : {same, opposite})
    {
        REQUIRE(pathsContain(paths, ShapeFillRule::NonZero, ring));
        REQUIRE(pathsContain(paths, ShapeFillRule::EvenOdd, ring));
        REQUIRE_FALSE(pathsContain(paths, ShapeFillRule::NonZero, outside));
        REQUIRE_FALSE(pathsContain(paths, ShapeFillRule::EvenOdd, outside));
        REQUIRE_FALSE(pathsContain(paths, ShapeFillRule::EvenOdd, hole));
    }
    REQUIRE(pathsContain(same, ShapeFillRule::NonZero, hole));
    REQUIRE_FALSE(pathsContain(opposite, ShapeFillRule::NonZero, hole));
}

TEST_CASE("pathsBounds, transformed and distanceToPaths cover every path", "[compound][geometry]")
{
    const std::vector<Path> paths{shape::rectPath({0, 0, 10, 10}), shape::rectPath({200, 300, 210, 310})};
    REQUIRE(must(pathsBounds(paths)) == Bounds{0, 0, 210, 310});
    REQUIRE_FALSE(pathsBounds({}).has_value());
    REQUIRE(must(pathsBounds(transformed(paths, Affine::translation({5, 5})))) == Bounds{5, 5, 215, 315});
    REQUIRE(distanceToPaths(paths, {205, 300}) == 0.0);
    REQUIRE(distanceToPaths(paths, {0, 20}) == 10.0);
}

TEST_CASE("hitShape on a compound shape follows its fill rule", "[compound][hit]")
{
    Drawing d;
    const NodeId evenOdd = d.addShape(testDonut(kOuter, kHole));
    REQUIRE(hitShape(d, {10, 50}, 1) == evenOdd);
    REQUIRE_FALSE(hitShape(d, {50, 50}, 1).has_value());              // the hole
    REQUIRE(hitShape(d, {25, 50}, 1) == evenOdd);                      // the stroke of the inner path
    REQUIRE(hitShape(d, {25, 50}, 1, HitMode::Outline) == evenOdd);    // and its line in outline view
    REQUIRE_FALSE(hitShape(d, {50, 50}, 1, HitMode::Outline).has_value());

    Drawing filled;
    const NodeId nonZero = filled.addShape(testDonut(kOuter, kHole, ShapeFillRule::NonZero));
    REQUIRE(hitShape(filled, {50, 50}, 1) == nonZero); // same direction: no hole
}

TEST_CASE("shapeTouchesBounds: a marquee inside the hole misses an even-odd shape", "[compound][hit][marquee]")
{
    const Bounds inHole{40, 40, 60, 60};
    REQUIRE_FALSE(shapeTouchesBounds(testDonut(kOuter, kHole), inHole));
    REQUIRE(shapeTouchesBounds(testDonut(kOuter, kHole, ShapeFillRule::NonZero), inHole));
    REQUIRE(shapeTouchesBounds(testDonut(kOuter, kHole), Bounds{20, 40, 30, 60})); // crosses the inner line
}

TEST_CASE("Moving, flipping and measuring a compound shape treats every path", "[compound][ops]")
{
    Drawing d;
    Shape s = testRect(0, 0, 10, 10);
    s.subpaths.push_back(shape::rectPath({200, 300, 210, 310}));
    const NodeId id = d.addShape(s);
    Selection sel;
    sel.only(id);
    REQUIRE(must(selops::selectionBounds(d, sel)) == Bounds{0, 0, 210, 310});
    REQUIRE(selops::transform(d, sel, Affine::translation({10, 0})));
    REQUIRE(d.find(id)->subpaths[0].anchors[0].pos == Point{10, 0});
    REQUIRE(d.find(id)->subpaths[1].anchors[0].pos == Point{210, 300});
    d.undo();
    REQUIRE(d.find(id)->subpaths[1].anchors[0].pos == Point{200, 300});
}

TEST_CASE("closePaths closes every open path of a shape", "[compound][ops]")
{
    Drawing d;
    Shape s;
    s.subpaths = {shape::linePath({0, 0}, {5, 5}), shape::linePath({10, 0}, {15, 5})};
    const NodeId id = d.addShape(s);
    Selection sel;
    sel.only(id);
    REQUIRE(selops::closePaths(d, sel));
    REQUIRE(d.find(id)->subpaths[0].closed);
    REQUIRE(d.find(id)->subpaths[1].closed);
}

TEST_CASE("deleteAnchors works inside one path and drops a path left too short", "[compound][ops][anchors]")
{
    Drawing d;
    Shape s = testRect(0, 0, 10, 10);
    s.subpaths.push_back(shape::linePath({50, 50}, {60, 60}));
    const NodeId id = d.addShape(s);
    Selection sel;
    sel.addAnchor({id, 1, 0}); // an end of the line
    selops::deleteAnchors(d, sel);
    REQUIRE(d.find(id) != nullptr);
    REQUIRE(d.find(id)->subpaths.size() == 1); // the line went, the square stays
    REQUIRE(d.find(id)->subpaths[0].anchors.size() == 4);

    sel.addAnchor({id, 0, 2});
    selops::deleteAnchors(d, sel);
    REQUIRE(d.find(id)->subpaths[0].anchors.size() == 3);
}

TEST_CASE("prune checks the path of an anchor as well as its index", "[compound][selection]")
{
    Drawing d;
    const NodeId id = d.addShape(testDonut(kOuter, kHole));
    Selection sel;
    sel.addAnchor({id, 1, 3}); // the last corner of the inner path
    sel.addAnchor({id, 2, 0}); // there is no third path
    sel.addAnchor({id, 0, 9}); // there is no such anchor
    sel.prune(d.document());
    REQUIRE(sel.anchors().size() == 1);
    REQUIRE(sel.hasAnchor({id, 1, 3}));
}

TEST_CASE("Direct: an anchor of the second path can be selected and moved alone", "[compound][direct]")
{
    SelectRig r;
    const NodeId id = r.drawing.addShape(testDonut({500, 0, 600, 100}, {525, 25, 575, 75}));
    r.selection.only(id);
    clickWith(r.direct, r, {525, 25});
    REQUIRE(r.selection.anchors().size() == 1);
    REQUIRE(r.selection.hasAnchor({id, 1, 0}));
    dragWith(r.direct, r, {525, 25}, {535, 35});
    REQUIRE(r.drawing.find(id)->subpaths[1].anchors[0].pos == Point{535, 35});
    REQUIRE(r.drawing.find(id)->subpaths[1].anchors[1].pos == Point{575, 25});
    REQUIRE(r.drawing.find(id)->subpaths[0].anchors[0].pos == Point{500, 0});
    r.drawing.undo();
    REQUIRE(r.drawing.find(id)->subpaths[1].anchors[0].pos == Point{525, 25});
}

TEST_CASE("Select moves a compound shape as one", "[compound][select]")
{
    SelectRig r;
    const NodeId id = r.drawing.addShape(testDonut({500, 0, 600, 100}, {525, 25, 575, 75}));
    dragWith(r.select, r, {510, 50}, {520, 50});
    REQUIRE(r.selection.ids() == std::vector<NodeId>{id});
    REQUIRE(r.drawing.find(id)->subpaths[0].anchors[0].pos == Point{510, 0});
    REQUIRE(r.drawing.find(id)->subpaths[1].anchors[0].pos == Point{535, 25});
}

TEST_CASE("litevector keeps every path and the fill rule", "[compound][io][litevector]")
{
    Drawing d;
    Shape s = testDonut(kOuter, kHole);
    s.subpaths.push_back(shape::linePath({0.1f, -7}, {1e6f, 3.3333333f})); // an open one
    d.setDocument({s, testDonut(kOuter, kHole, ShapeFillRule::NonZero)}, 640, 480);
    const std::string text = written(d);
    const auto loaded = must(parsed(text));
    REQUIRE(loaded.shapes().size() == 2);
    REQUIRE(loaded.shapes()[0].subpaths.size() == 3);
    REQUIRE(loaded.shapes()[0].subpaths == d.shapes()[0].subpaths);
    REQUIRE(loaded.shapes()[0].fillRule == ShapeFillRule::EvenOdd);
    REQUIRE(loaded.shapes()[1].fillRule == ShapeFillRule::NonZero);
    for (std::size_t n = 0; n < text.size(); ++n) // and a cut-off file is still refused
        REQUIRE_FALSE(parsed(text.substr(0, n)).has_value());
}

TEST_CASE("SVG: a compound shape is one path with every subpath, and says even-odd only when it is", "[compound][svg]")
{
    Drawing d;
    d.addShape(testDonut(kOuter, kHole));
    REQUIRE(has(svgOf(d), "<path d=\"M0 0 L100 0 L100 100 L0 100 L0 0 Z M25 25 L75 25 L75 75 L25 75 L25 25 Z\" fill-rule=\"evenodd\" fill=\""));

    Drawing plain;
    plain.addShape(testDonut(kOuter, kHole, ShapeFillRule::NonZero));
    REQUIRE(has(svgOf(plain), "<path d=\"M0 0 L100 0 L100 100 L0 100 L0 0 Z M25 25 L75 25 L75 75 L25 75 L25 25 Z\" fill=\""));
    REQUIRE_FALSE(has(svgOf(plain), "fill-rule"));
}
