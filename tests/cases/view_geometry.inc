// core/viewport/view_geometry.hpp: where the page sits in the view, whether a
// scrollbar shows, and how long its thumb is. The arithmetic alone, with no
// Viewport (viewport.inc covers it through the Viewport).

TEST_CASE("computeViewGeometry: a page that fits has no bars and is centered", "[viewport][geometry]")
{
    // 100 x 80 page at 1:1 in a 300 x 200 view: content is 148 x 128.
    const ViewGeometry g = computeViewGeometry(100, 80, 1.0, 300, 200);
    REQUIRE(near(g.cw, 100 + 2 * kViewMargin, 0.001));
    REQUIRE(near(g.ch, 80 + 2 * kViewMargin, 0.001));
    REQUIRE_FALSE(g.hbar);
    REQUIRE_FALSE(g.vbar);
    REQUIRE(g.availW == 300.0);
    REQUIRE(g.availH == 200.0);
    REQUIRE(near(g.offX, (300 - g.cw) / 2, 0.001));
    REQUIRE(near(g.offY, (200 - g.ch) / 2, 0.001));
    REQUIRE(g.maxX == 0.0);
    REQUIRE(g.maxY == 0.0);
}

TEST_CASE("computeViewGeometry: an axis that overflows scrolls and is not centered", "[viewport][geometry]")
{
    // Wide but not tall: only a horizontal bar, which takes height from the view.
    const ViewGeometry g = computeViewGeometry(1000, 50, 1.0, 300, 200);
    REQUIRE(g.hbar);
    REQUIRE_FALSE(g.vbar);
    REQUIRE(g.availW == 300.0);
    REQUIRE(g.availH == 200.0 - kScrollbarSize);
    REQUIRE(near(g.maxX, g.cw - 300.0, 0.001));
    REQUIRE(g.offX == 0.0);
    REQUIRE(g.maxY == 0.0);
    REQUIRE(g.offY > 0.0); // the other axis still fits, so it is centered
}

TEST_CASE("computeViewGeometry: a bar can make the other bar necessary", "[viewport][geometry]")
{
    // The page just fits the height, but the horizontal bar eats 12 units of it,
    // so the vertical bar is needed too: settled by the second pass.
    const double docH = 200.0 - 2 * kViewMargin - 5.0; // fits 200 with 5 to spare
    const ViewGeometry g = computeViewGeometry(1000, docH, 1.0, 300, 200);
    REQUIRE(g.hbar);
    REQUIRE(g.vbar);
    REQUIRE(g.availW == 300.0 - kScrollbarSize);
    REQUIRE(g.availH == 200.0 - kScrollbarSize);
}

TEST_CASE("computeViewGeometry: half a pixel of slack stops a bar appearing from rounding", "[viewport][geometry]")
{
    const double exact = 300.0 - 2 * kViewMargin;
    REQUIRE_FALSE(computeViewGeometry(exact, 10, 1.0, 300, 200).hbar);        // fits exactly
    REQUIRE_FALSE(computeViewGeometry(exact + 0.4, 10, 1.0, 300, 200).hbar); // within the slack
    REQUIRE(computeViewGeometry(exact + 0.6, 10, 1.0, 300, 200).hbar);       // clearly over
}

TEST_CASE("computeViewGeometry: pxScale scales the page, not the margin", "[viewport][geometry]")
{
    const ViewGeometry half = computeViewGeometry(200, 100, 0.5, 1000, 1000);
    REQUIRE(near(half.cw, 100 + 2 * kViewMargin, 0.001));
    REQUIRE(near(half.ch, 50 + 2 * kViewMargin, 0.001));
    const ViewGeometry twice = computeViewGeometry(200, 100, 2.0, 1000, 1000);
    REQUIRE(near(twice.cw, 400 + 2 * kViewMargin, 0.001));
}

TEST_CASE("computeViewGeometry: an empty or tiny view gives sizes of zero, never negative or NaN", "[viewport][geometry]")
{
    for (const auto& [w, h] : {std::pair{0.0, 0.0}, {5.0, 5.0}, {0.0, 300.0}, {300.0, 1.0}})
    {
        const ViewGeometry g = computeViewGeometry(816, 1056, 1.0, w, h);
        for (double v : {g.cw, g.ch, g.availW, g.availH, g.offX, g.offY, g.maxX, g.maxY})
        {
            REQUIRE(std::isfinite(v));
            REQUIRE(v >= 0.0);
        }
        REQUIRE(g.availW <= w);
        REQUIRE(g.availH <= h);
    }
}

TEST_CASE("computeViewGeometry: the visible area plus what scrolls is always the content", "[viewport][geometry]")
{
    for (double scale : {0.1, 0.5, 1.0, 3.0})
        for (double viewW : {100.0, 400.0, 2000.0})
        {
            const ViewGeometry g = computeViewGeometry(816, 1056, scale, viewW, 500);
            REQUIRE(near(g.availW + g.maxX, std::max(g.cw, g.availW), 0.001));
            REQUIRE(near(g.availH + g.maxY, std::max(g.ch, g.availH), 0.001));
            REQUIRE((g.offX == 0.0 || g.maxX == 0.0)); // centered or scrolling, never both
            REQUIRE((g.offY == 0.0 || g.maxY == 0.0));
        }
}

TEST_CASE("Viewport geometry is computeViewGeometry of its own state", "[viewport][geometry]")
{
    Viewport vp(816, 1056);
    vp.setDpr(1.5);
    vp.setViewSize(640, 480);
    vp.zoomAboutCenter(2.0);
    const ViewGeometry a = vp.geometry();
    const ViewGeometry b = computeViewGeometry(vp.docW(), vp.docH(), vp.pxScale(), vp.viewW(), vp.viewH());
    REQUIRE(a.cw == b.cw);
    REQUIRE(a.ch == b.ch);
    REQUIRE(a.hbar == b.hbar);
    REQUIRE(a.vbar == b.vbar);
    REQUIRE(a.availW == b.availW);
    REQUIRE(a.availH == b.availH);
    REQUIRE(a.maxX == b.maxX);
    REQUIRE(a.maxY == b.maxY);
}

TEST_CASE("scrollbarThumb: the thumb is proportional to what is visible", "[viewport][geometry]")
{
    // Half of the content visible on a 400 track: a thumb of 200 (track^2 / content).
    const Thumb t = scrollbarThumb(400.0, 800.0, 0.0, 400.0);
    REQUIRE(near(t.len, 200.0, 0.001));
    REQUIRE(t.pos == 0.0);
}

TEST_CASE("scrollbarThumb: the thumb moves from the start to the end of the track", "[viewport][geometry]")
{
    const double track = 400.0, content = 800.0, maxScroll = 400.0;
    const Thumb start = scrollbarThumb(track, content, 0.0, maxScroll);
    const Thumb mid = scrollbarThumb(track, content, 200.0, maxScroll);
    const Thumb end = scrollbarThumb(track, content, 400.0, maxScroll);
    REQUIRE(start.pos == 0.0);
    REQUIRE(near(mid.pos, (track - mid.len) / 2, 0.001));
    REQUIRE(near(end.pos + end.len, track, 0.001)); // flush with the end
}

TEST_CASE("scrollbarThumb: never shorter than kMinThumbLen, never longer than the track", "[viewport][geometry]")
{
    REQUIRE(scrollbarThumb(400.0, 400000.0, 0.0, 399600.0).len == kMinThumbLen); // huge content
    REQUIRE(scrollbarThumb(400.0, 100.0, 0.0, 0.0).len == 400.0);               // content smaller than the track
    REQUIRE(scrollbarThumb(10.0, 4000.0, 0.0, 3990.0).len == 10.0);              // a track shorter than the minimum
}

TEST_CASE("scrollbarThumb: nothing to scroll puts the thumb at the start", "[viewport][geometry]")
{
    const Thumb t = scrollbarThumb(400.0, 400.0, 0.0, 0.0);
    REQUIRE(t.pos == 0.0);
    REQUIRE(t.len == 400.0);
    REQUIRE(scrollbarThumb(0.0, 0.0, 0.0, 0.0).len == 0.0); // an empty track: no NaN
}

TEST_CASE("Scroll reach: artwork off the page widens the range without moving the page", "[viewport][geometry]")
{
    Viewport vp(800, 600);
    vp.setViewSize(1000, 800); // the page fits at 100%
    const ViewGeometry before = vp.geometry();
    REQUIRE_FALSE((before.hbar || before.vbar));
    const Point origin = vp.toDoc(0, 0);

    vp.setReach(Bounds{100, 100, 200, 200}); // on the page: nothing changes
    REQUIRE_FALSE((vp.geometry().hbar || vp.geometry().vbar));

    vp.setReach(Bounds{-5000, 100, 3000, 200});
    const ViewGeometry g = vp.geometry();
    REQUIRE(g.hbar);
    REQUIRE((g.minX < 0 && g.maxX > 0));
    REQUIRE((g.offX == before.offX && g.offY == before.offY));
    REQUIRE((vp.toDoc(0, 0).x == origin.x && vp.toDoc(0, 0).y == origin.y));

    // Both ends can be brought into view, and no further.
    vp.scrollTo(-1e9, 0);
    REQUIRE(std::abs(vp.toDoc(kViewMargin, 0).x + 5000) < 1e-9);
    vp.scrollTo(1e9, 0);
    REQUIRE(std::abs(vp.toDoc(vp.geometry().availW - kViewMargin, 0).x - 3000) < 1e-9);
}

TEST_CASE("Scroll reach: deleting far artwork leaves the view, which can only come back", "[viewport][geometry]")
{
    Viewport vp(800, 600);
    vp.setViewSize(1000, 800);
    vp.setReach(Bounds{4000, 0, 5000, 100});
    vp.scrollTo(3000, 0);
    const double x = vp.scrollX();
    vp.setReach(std::nullopt);
    REQUIRE(vp.scrollX() == x);
    REQUIRE(vp.geometry().hbar); // the way back
    vp.scrollTo(x + 500, 0);
    REQUIRE(vp.scrollX() == x);
    vp.scrollTo(x - 500, 0);
    REQUIRE(vp.scrollX() == x - 500);
    vp.scrollTo(0, 0);
    REQUIRE_FALSE(vp.geometry().hbar);
}

TEST_CASE("Scroll reach: the thumb covers the whole range, and dragging it gets there", "[viewport][geometry]")
{
    Viewport vp(800, 600);
    vp.setViewSize(1000, 800);
    vp.setReach(Bounds{-3000, 0, 800, 600});
    const ViewGeometry g = vp.geometry();
    const Thumb t = vp.horizontalThumb(g);
    REQUIRE(std::abs(t.pos + t.len - g.availW) < 1e-6); // at the right end
    REQUIRE(vp.pressScrollbar(t.pos + 1, 800 - 1));
    vp.dragTo(-2000, 800 - 1);
    REQUIRE(std::abs(vp.scrollX() - g.minX) < 1e-6);
}
