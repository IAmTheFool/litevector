// The dock: the layout of the panels, its saved text, and where things are.

TEST_CASE("The panel table is in PanelId order with unique keys", "[dock]")
{
    for (std::size_t i = 0; i < kPanelCount; ++i)
    {
        CHECK(static_cast<std::size_t>(kPanelInfos[i].id) == i);
        CHECK(panelFromKey(kPanelInfos[i].key) == kPanelInfos[i].id);
    }
    CHECK_FALSE(panelFromKey("nothing"));
}

TEST_CASE("Hiding keeps a panel's place and showing brings it to the front", "[dock]")
{
    DockLayout layout;
    CHECK(layout.isFront(PanelId::Swatches));
    CHECK_FALSE(layout.isFront(PanelId::Pathfinder));
    layout.toggle(PanelId::Pathfinder);
    CHECK(layout.isFront(PanelId::Pathfinder));
    layout.toggle(PanelId::Pathfinder);
    CHECK(layout.hidden(PanelId::Pathfinder));
    CHECK(layout.isFront(PanelId::Swatches));
    layout.toggleCollapsed(PanelId::Swatches);
    CHECK_FALSE(layout.isFront(PanelId::Swatches));
    layout.toggle(PanelId::Pathfinder);
    CHECK(layout.isFront(PanelId::Pathfinder));
    CHECK(layout.groups().size() == 3);
}

TEST_CASE("Panels can be floated, tabbed and docked again", "[dock]")
{
    DockLayout layout;
    layout.move({PanelId::Pathfinder}, {DockTarget::Kind::Float, std::nullopt, 40, 50});
    REQUIRE(layout.groups().size() == 4);
    CHECK(layout.groups().back().floating);
    CHECK(layout.groups().back().x == 40);
    CHECK(layout.groups()[1].panels == std::vector<PanelId>{PanelId::Swatches});

    layout.move({PanelId::Pathfinder}, {DockTarget::Kind::Tab, PanelId::Layers});
    CHECK(layout.groupOf(PanelId::Pathfinder) == layout.groupOf(PanelId::Layers));
    CHECK(layout.isFront(PanelId::Pathfinder));

    layout.move({PanelId::Pathfinder}, {DockTarget::Kind::Dock, PanelId::Transform});
    CHECK(layout.groupOf(PanelId::Pathfinder) == 0);
    CHECK_FALSE(layout.groups()[0].floating);
    CHECK(layout.groups()[layout.groupOf(PanelId::Layers)].active == PanelId::Layers);

    // A whole group goes to the bottom.
    layout.move({PanelId::Transform, true}, {DockTarget::Kind::Dock});
    CHECK(layout.groupOf(PanelId::Transform) == layout.groups().size() - 1);
}

TEST_CASE("Dropping a group on itself changes nothing", "[dock]")
{
    DockLayout layout;
    const auto before = layout.lines();
    layout.move({PanelId::Swatches, true}, {DockTarget::Kind::Dock, PanelId::Swatches});
    CHECK(layout.lines() == before);
    layout.move({PanelId::Swatches, true}, {DockTarget::Kind::Tab, PanelId::Pathfinder});
    CHECK(layout.lines() == before);
    layout.move({PanelId::Layers}, {DockTarget::Kind::Dock, PanelId::Layers});
    CHECK(layout.lines() == before);
}

TEST_CASE("The dock layout reads back what it wrote", "[dock]")
{
    DockLayout layout;
    layout.move({PanelId::Layers}, {DockTarget::Kind::Float, std::nullopt, 12, 34});
    layout.hide(PanelId::Pathfinder);
    layout.toggleCollapsed(PanelId::Transform);
    const DockLayout back = DockLayout::parse(layout.lines());
    CHECK(back.lines() == layout.lines());
    CHECK(back.hidden(PanelId::Pathfinder));
    CHECK(back.groups().back().floating);
}

TEST_CASE("A damaged dock layout still holds every panel once", "[dock]")
{
    CHECK(DockLayout::parse({}).lines() == DockLayout().lines());
    CHECK(DockLayout::parse({"nonsense", "docked,a,b"}).lines() == DockLayout().lines());
    const DockLayout partial = DockLayout::parse({"float,x,9,0,unknown,layers;layers;future"});
    REQUIRE(partial.groups().size() == kPanelCount);
    CHECK(partial.groups()[0].panels == std::vector<PanelId>{PanelId::Layers});
    CHECK(partial.groups()[0].x == 0);
}

TEST_CASE("Docked groups stack and the Layers fill the rest", "[dock]")
{
    const DockLayout layout;
    const dock::Heights heights{100, 60, 70, 0};
    const auto places = dock::place(layout, heights, 1000, 600);
    REQUIRE(places.size() == 3);
    CHECK(places[0].x == 780);
    CHECK(places[1].y == 124);
    CHECK(places[2].y == 208);
    CHECK(places[2].y + places[2].height() == 600);
    CHECK(dock::columnWidth(layout) == 220);

    DockLayout none;
    for (const PanelInfo& info : kPanelInfos)
        none.hide(info.id);
    CHECK(dock::place(none, heights, 1000, 600).empty());
    CHECK(dock::columnWidth(none) == 0);
}

TEST_CASE("A floating panel stays within reach", "[dock]")
{
    DockLayout layout;
    layout.move({PanelId::Layers}, {DockTarget::Kind::Float, std::nullopt, 5000, -40});
    const auto places = dock::place(layout, {100, 60, 70, 0}, 1000, 600);
    CHECK(places.back().x == 780);
    CHECK(places.back().y == 0);

    layout.move({PanelId::Layers}, {DockTarget::Kind::Float, std::nullopt, 10, 5000});
    const auto low = dock::place(layout, {100, 60, 70, 0}, 1000, 600);
    CHECK(low.back().y + low.back().height() == 600);
}

TEST_CASE("A dragged panel tabs, docks or floats by where it is released", "[dock]")
{
    const DockLayout layout;
    const dock::Heights heights{100, 60, 70, 0};
    const auto drop = [&](float x, float y) { return dock::dropAt(layout, heights, 1000, 600, {PanelId::Pathfinder}, x, y, 10, 5); };
    CHECK(drop(900, 10).target.kind == DockTarget::Kind::Tab);
    CHECK(drop(900, 10).target.anchor == PanelId::Transform);
    CHECK(drop(900, 40).target.kind == DockTarget::Kind::Dock);
    CHECK(drop(900, 40).target.anchor == PanelId::Transform);
    CHECK_FALSE(drop(900, 590).target.anchor);
    CHECK(drop(300, 200).target.kind == DockTarget::Kind::Float);
    CHECK(drop(300, 200).target.x == 290);
}

TEST_CASE("A tab strip's parts", "[dock]")
{
    const std::vector<PanelId> two{PanelId::Swatches, PanelId::Pathfinder};
    CHECK(dock::hitHeader(two, 5).panel == PanelId::Swatches);
    CHECK(dock::hitHeader(two, dock::tabStrip(two)[1].x + 1).panel == PanelId::Pathfinder);
    CHECK(dock::hitHeader(two, dock::kChevronX + 1).part == dock::HeaderHit::Part::Collapse);
    CHECK(dock::hitHeader(two, dock::kCloseX + 1).part == dock::HeaderHit::Part::Close);
    CHECK(dock::hitHeader(two, 160).part == dock::HeaderHit::Part::Blank);
    const auto all = dock::tabStrip({PanelId::Transform, PanelId::Swatches, PanelId::Pathfinder, PanelId::Layers});
    CHECK(all.back().x + all.back().width <= dock::kChevronX + 0.01f);
}
