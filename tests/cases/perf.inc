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
