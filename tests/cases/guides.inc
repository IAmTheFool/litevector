// Rulers, guides and the grid (step 3.3).
namespace
{
std::vector<Guide> guidesOf(const AppState& s) { return s.drawing.document().guides; }
} // namespace

TEST_CASE("Ruler: ticks are round numbers a readable distance apart", "[ruler]")
{
    REQUIRE(ruler::niceStep(0.7) == 1.0);
    REQUIRE(ruler::niceStep(1.1) == 2.0);
    REQUIRE(ruler::niceStep(3.0) == 5.0);
    REQUIRE(ruler::niceStep(5.0) == 5.0);
    REQUIRE(ruler::niceStep(5.1) == 10.0);
    REQUIRE(ruler::niceStep(130.0) == 200.0);
    REQUIRE(ruler::niceStep(0.03) == 0.05);
    // At 100% a labelled tick every 100 units: at least 60 pixels apart.
    REQUIRE(ruler::majorStep(1.0) == 100.0);
    REQUIRE(ruler::majorStep(4.0) == 20.0);
    REQUIRE(ruler::majorStep(0.1) == 1000.0);
    for (double k : {0.05, 0.3, 1.0, 2.5, 16.0, 64.0})
        REQUIRE(ruler::majorStep(k) * k >= ruler::kMinMajorPx * (1 - 1e-9));

    const auto t = ruler::ticks(0, 200, 1.0); // minor ticks every 20
    REQUIRE(t.size() == 11);
    REQUIRE(t.front().pos == 0.0);
    REQUIRE(t.front().major);
    REQUIRE_FALSE(t[1].major);
    REQUIRE(t[5].major);
    REQUIRE(t[5].pos == 100.0);
    REQUIRE(t.back().pos == 200.0);
    REQUIRE(ruler::ticks(-50, -10, 1.0).front().pos == -40.0); // left of the page works too
    REQUIRE(ruler::ticks(10, 5, 1.0).empty());
    REQUIRE(ruler::ticks(0, 100, 0.0).empty());
    REQUIRE(ruler::ticks(0, 1e9, 1.0).size() < 6000); // never a runaway list
}

TEST_CASE("Grid: a fine grid zooms out into a coarser one that lines up with it", "[grid]")
{
    REQUIRE(ruler::gridSpacingFor(10, 1.0) == 10.0);
    REQUIRE(ruler::gridSpacingFor(10, 0.6) == 10.0); // 6 px: just enough
    REQUIRE(ruler::gridSpacingFor(10, 0.45) == 50.0);
    REQUIRE(ruler::gridSpacingFor(10, 0.05) == 250.0);
    REQUIRE(ruler::gridSpacingFor(10, 0.001) * 0.001 >= ruler::kMinGridPx);
    REQUIRE(ruler::gridSpacingFor(0, 1.0) == 0.0);
    REQUIRE(ruler::gridSpacingFor(10, 0.0) == 0.0);
}

TEST_CASE("Guides: add, move and remove are one undo step each", "[guides]")
{
    AppState s;
    guidecmd::begin(s, true, -1, 40); // pulled from the left ruler
    guidecmd::move(s, 120, false);
    guidecmd::move(s, 125, false);
    REQUIRE(guidesOf(s).empty()); // nothing is in the document until release
    oneStep(s, [&] { REQUIRE(guidecmd::end(s)); });
    REQUIRE(guidesOf(s) == std::vector<Guide>{{true, 125}});

    guidecmd::begin(s, false, -1, 5);
    guidecmd::move(s, 300, false);
    oneStep(s, [&] { REQUIRE(guidecmd::end(s)); });
    REQUIRE(guidesOf(s).size() == 2);

    guidecmd::begin(s, true, 0, 125); // take hold of the first
    guidecmd::move(s, 60, false);
    oneStep(s, [&] { REQUIRE(guidecmd::end(s)); });
    REQUIRE(guidesOf(s)[0] == Guide{true, 60});

    guidecmd::begin(s, false, 1, 300); // put the second back on a ruler
    guidecmd::move(s, 10, true);
    oneStep(s, [&] { REQUIRE(guidecmd::end(s)); });
    REQUIRE(guidesOf(s) == std::vector<Guide>{{true, 60}});
}

TEST_CASE("Guides: dropped on a ruler or cancelled, a new guide is not made", "[guides]")
{
    AppState s;
    guidecmd::begin(s, false, -1, 5);
    guidecmd::move(s, 7, true); // never left the ruler
    REQUIRE_FALSE(guidecmd::end(s));
    guidecmd::begin(s, false, -1, 5);
    guidecmd::move(s, 70, false);
    guidecmd::cancel(s);
    REQUIRE_FALSE(guidecmd::end(s));
    REQUIRE(guidesOf(s).empty());
    REQUIRE_FALSE(s.drawing.canUndo());
    REQUIRE_FALSE(s.guideDrag.active);
}

TEST_CASE("Guides: a press takes the nearest guide within a few screen pixels", "[guides]")
{
    AppState s;
    s.drawing.setGuides({{true, 100}, {false, 200}, {true, 103}});
    REQUIRE(guidecmd::guideAt(s, {101, 50}, 1.0) == 0);
    REQUIRE(guidecmd::guideAt(s, {102.6, 50}, 1.0) == 2); // nearer to the third
    REQUIRE(guidecmd::guideAt(s, {50, 202}, 1.0) == 1);
    REQUIRE_FALSE(guidecmd::guideAt(s, {50, 50}, 1.0).has_value());
    REQUIRE_FALSE(guidecmd::guideAt(s, {110, 50}, 1.0).has_value());
    REQUIRE(guidecmd::guideAt(s, {110, 50}, 4.0).has_value()); // zoomed out: the reach is in screen pixels
    s.showGuides = false;
    REQUIRE_FALSE(guidecmd::guideAt(s, {100, 50}, 1.0).has_value()); // hidden guides cannot be grabbed
}

TEST_CASE("Guides: clear, and bad lists are refused", "[guides]")
{
    AppState s;
    s.drawing.setGuides({{true, 1}, {false, 2}});
    oneStep(s, [&] { REQUIRE(guidecmd::clearAll(s)); });
    REQUIRE_FALSE(guidecmd::clearAll(s)); // already none
    REQUIRE_FALSE(s.drawing.setGuides({{true, std::nan("")}}));
    REQUIRE_FALSE(s.drawing.setGuides({{true, 1e12}}));
    REQUIRE(s.drawing.setGuides(std::vector<Guide>(kMaxGuides, Guide{true, 1})));
    REQUIRE_FALSE(s.drawing.setGuides(std::vector<Guide>(kMaxGuides + 1, Guide{true, 1})));
}

TEST_CASE("Guides: they are saved with the file and kept by New and Open", "[guides]")
{
    AppState s;
    s.drawing.setGuides({{true, 12.5}, {false, -30}});
    std::stringstream ss;
    litevector::write(ss, s.drawing);
    REQUIRE(ss.str().find("\nG 2\nV 12.5\nH -30\n") != std::string::npos);
    const auto loaded = litevector::parse(ss);
    REQUIRE(loaded.has_value());
    REQUIRE(must(loaded).guides == std::vector<Guide>{{true, 12.5}, {false, -30}});
    Drawing other;
    ss.clear();
    ss.seekg(0);
    REQUIRE(litevector::read(ss, other));
    REQUIRE(other.document().guides.size() == 2);
    REQUIRE_FALSE(other.canUndo()); // opening starts a new history

    AppState fresh;
    std::stringstream none;
    litevector::write(none, fresh.drawing);
    REQUIRE(none.str().find("\nG ") == std::string::npos); // no guides, no section: older files stay valid
    s.newDocument(100, 100);
    REQUIRE(s.drawing.document().guides.empty());
}

TEST_CASE("Guides: a damaged guides section refuses the file", "[guides]")
{
    AppState s;
    s.drawing.setGuides({{true, 5}});
    std::stringstream good;
    litevector::write(good, s.drawing);
    const std::string text = good.str();
    const auto with = [&](const std::string& from, const std::string& to)
    {
        std::string bad = text;
        const std::size_t at = bad.find(from);
        REQUIRE(at != std::string::npos);
        bad.replace(at, from.size(), to);
        std::stringstream in(bad);
        return litevector::parse(in).has_value();
    };
    REQUIRE(with("V 5", "V 5"));
    REQUIRE_FALSE(with("G 1", "G 0"));    // a section with no guides
    REQUIRE_FALSE(with("G 1", "G 2"));    // a guide missing
    REQUIRE_FALSE(with("V 5", "X 5"));    // neither V nor H
    REQUIRE_FALSE(with("V 5", "V 1e30")); // out of range
    REQUIRE_FALSE(with("V 5", "V nan"));
    REQUIRE_FALSE(with("V 5\n", "V 5\nV 6\n")); // more than counted
}
