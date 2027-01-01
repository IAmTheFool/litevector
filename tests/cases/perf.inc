// The speed drawing (tests/perf) and the summing up of times. No time is checked
// here: see litevector_perf and docs/performance.md.

TEST_CASE("Perf: the big drawing has 10,000 objects and is a valid document", "[perf]")
{
    const Drawing d = perftest::bigDrawing();
    REQUIRE(d.shapes().size() == std::size_t{perftest::kObjects});
    REQUIRE_FALSE(validateDocument(d.document()).has_value());
    REQUIRE(d.document().nodes.size() == 1 + 10 + 1000 + 10000);
}

TEST_CASE("Perf: the see-through drawing has 100 faded groups", "[perf]")
{
    const Drawing d = perftest::bigDrawing(true);
    std::size_t layers = 0;
    for (const PaintStep& step : paintSteps(d.document()))
        layers += step.kind == PaintStep::Kind::LayerBegin ? 1 : 0;
    REQUIRE(layers == 100);
}

TEST_CASE("Perf: median, 95th percentile and maximum", "[perf]")
{
    REQUIRE(perf::summarize({}).count == 0);
    const perf::Summary s = perf::summarize({5, 1, 4, 2});
    REQUIRE(s.median == 3.0);
    REQUIRE(s.p95 == 5.0);
    REQUIRE(s.max == 5.0);
}

TEST_CASE("Perf: the timed pan zooms past the fit and goes back and forth", "[perf]")
{
    for (const double dpr : {1.0, 1.5})
    {
        ZoomView view(1920, 1080);
        perf::PanSweep sweep;
        sweep.step(view, 125); // no size yet: nothing happens
        REQUIRE(view.zoom() == 1.0);
        view.setViewSize(800, 560);
        view.setDpr(dpr);
        view.requestFit();
        const double fitted = view.zoom();
        bool turnedX = false, turnedY = false;
        double x = 0, y = 0;
        for (int i = 0; i < 200; ++i)
        {
            const unsigned before = view.revision();
            sweep.step(view, 125);
            const ViewGeometry g = view.geometry();
            REQUIRE(std::abs(view.zoom() - fitted * 1.25) < 1e-9);
            REQUIRE((g.maxX > 0 && g.maxY > 0));
            REQUIRE((view.scrollX() >= 0 && view.scrollX() <= g.maxX));
            REQUIRE((view.scrollY() >= 0 && view.scrollY() <= g.maxY));
            REQUIRE(view.revision() != before);
            if (i > 0)
            {
                REQUIRE((view.scrollX() != x || view.scrollY() != y));
                turnedX = turnedX || view.scrollX() < x;
                turnedY = turnedY || view.scrollY() < y;
            }
            x = view.scrollX();
            y = view.scrollY();
        }
        REQUIRE((turnedX && turnedY));
    }
}

TEST_CASE("Pan reuse: only a move by whole device pixels keeps the picture", "[viewport]")
{
    const ShownView was{10, 20, 0.5, 800, 600, 1.25};
    ShownView now = was;
    REQUIRE((panDelta(was, now) && panDelta(was, now)->x == 0));
    now.ox -= 16; // 20 device pixels
    now.oy += 0.8; // 1 device pixel
    const auto by = panDelta(was, now);
    REQUIRE(by);
    REQUIRE(std::abs(by->x + 16) < 1e-9);
    REQUIRE(std::abs(by->y - 0.8) < 1e-9);
    now.ox = was.ox + 0.5; // not a whole device pixel
    REQUIRE_FALSE(panDelta(was, now));
    now = was;
    now.ox += 800; // nothing stays in view
    REQUIRE_FALSE(panDelta(was, now));
    now = was;
    now.k = 0.6;
    REQUIRE_FALSE(panDelta(was, now));
    now = was;
    now.availW = 788;
    REQUIRE_FALSE(panDelta(was, now));
}

TEST_CASE("Zoom preview: the stretched picture stands where a repaint would put it", "[viewport]")
{
    const ShownView was{10, 20, 0.5, 800, 600, 1.25, 812, 612};
    ShownView now = was;
    now.k = 0.75;
    now.ox = -30;
    now.oy = 4;
    now.availW = 788; // a scrollbar appeared: still the same canvas
    const auto s = zoomStretch(was, now);
    REQUIRE(s);
    for (const double doc : {0.0, 100.0, 1920.0})
    {
        REQUIRE(std::abs((was.ox + doc * was.k) * s->scale + s->offset.x - (now.ox + doc * now.k)) < 1e-9);
        REQUIRE(std::abs((was.oy + doc * was.k) * s->scale + s->offset.y - (now.oy + doc * now.k)) < 1e-9);
    }
    now.viewW = 900; // the canvas was resized: its pixels are gone
    REQUIRE_FALSE(zoomStretch(was, now));
}

TEST_CASE("Zoom preview: only for a slow drawing, and only without blank edges", "[viewport]")
{
    const Stretch in{1.1, {-40, -30}}, out{1 / 1.1, {36, 27}};
    REQUIRE(previewsZoom(in, 800, 600, 100));
    REQUIRE_FALSE(previewsZoom(in, 800, 600, 5)); // quick to repaint sharp
    REQUIRE_FALSE(previewsZoom(out, 800, 600, 100)); // would flash at the edges
}

TEST_CASE("Perf: the paint log gives a line per batch", "[perf]")
{
    perf::FrameTimes times(2);
    REQUIRE_FALSE(times.add(1.0, std::nullopt));
    const auto line = times.add(3.0, 16.0);
    REQUIRE(line.value_or("") == "paint median 2.00 p95 3.00 max 3.00 ms | frame median 16.00 p95 16.00 ms (2 paints)");
    REQUIRE_FALSE(times.add(1.0, 16.0));
}

TEST_CASE("Perf: slow paints close a batch after 5 seconds", "[perf]")
{
    perf::FrameTimes times;
    REQUIRE_FALSE(times.add(900.0, std::nullopt));
    REQUIRE_FALSE(times.add(900.0, 3000.0));
    REQUIRE(times.add(900.0, 3000.0).has_value());
}
