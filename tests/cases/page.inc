// Variable page size: core/document/page_size.hpp, Drawing size, Viewport
// re-fit, file format v2, and New document in AppState.

// ---- parsePageSize and presets ----

TEST_CASE("parsePageSize accepts whole numbers from 1 to 8192", "[page]")
{
    REQUIRE(parsePageSize("1") == 1);
    REQUIRE(parsePageSize("816") == 816);
    REQUIRE(parsePageSize("8192") == 8192);
    REQUIRE(parsePageSize("  640 ") == 640);
    REQUIRE(parsePageSize("0042") == 42);
}

TEST_CASE("parsePageSize rejects everything else", "[page]")
{
    for (const char* bad : {"", " ", "0", "8193", "99999", "100000", "12a", "-5", "+5", "1e3", "3.5", "1 2", "٣"})
        REQUIRE_FALSE(parsePageSize(bad).has_value());
}

TEST_CASE("The page presets are in range and Letter is the default page", "[page]")
{
    for (const PagePreset& p : kPagePresets)
    {
        REQUIRE(p.width >= kMinPageSize);
        REQUIRE(p.width <= kMaxPageSize);
        REQUIRE(p.height >= kMinPageSize);
        REQUIRE(p.height <= kMaxPageSize);
    }
    REQUIRE(kPagePresets[0].width == static_cast<int>(kPageW));
    REQUIRE(kPagePresets[0].height == static_cast<int>(kPageH));
}

// ---- Drawing size ----

TEST_CASE("Drawing starts with the default page", "[page]")
{
    const Drawing d;
    REQUIRE(d.width() == 816);
    REQUIRE(d.height() == 1056);
}

// ---- Viewport ----

TEST_CASE("Viewport setDocSize fits the new page", "[page][viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(1000, 700);
    REQUIRE(vp.zoom() < 1.0f); // the Letter page does not fit at 100%
    vp.setDocSize(200, 100);
    REQUIRE(vp.docW() == 200.0f);
    REQUIRE(vp.docH() == 100.0f);
    REQUIRE(vp.zoom() == 1.0f); // a small page shows at 100%
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);

    vp.setDocSize(4000, 3000);
    REQUIRE(near(vp.zoom(), (700 - 2 * kViewMargin) / 3000.0f, 0.0005f)); // height is the tight axis
}

TEST_CASE("Viewport setDocSize resets a scrolled view", "[page][viewport]")
{
    Viewport vp(4000, 4000);
    vp.setViewSize(500, 500);
    vp.zoomAboutCenter(2.0f);
    vp.beginPan(100, 100);
    vp.dragTo(0, 0);
    vp.endDrag();
    REQUIRE(vp.scrollX() > 0.0f);
    vp.setDocSize(5000, 5000);
    REQUIRE(vp.scrollX() == 0.0f);
    REQUIRE(vp.scrollY() == 0.0f);
}

TEST_CASE("Viewport setDocSize to the same size keeps the user's zoom", "[page][viewport]")
{
    Viewport vp(kPageW, kPageH);
    vp.setViewSize(1000, 700);
    vp.zoomAboutCenter(2.0f);
    const float z = vp.zoom();
    const unsigned rev = vp.revision();
    vp.setDocSize(kPageW, kPageH);
    REQUIRE(vp.zoom() == z);
    REQUIRE(vp.revision() == rev);
}

TEST_CASE("Viewport maps the page corner to document 0,0 for a non-default page", "[page][viewport]")
{
    Viewport vp(1920, 1080);
    vp.setViewSize(5000, 5000);
    const ViewGeometry g = vp.geometry();
    const Point p = vp.toDoc(g.offX + kViewMargin, g.offY + kViewMargin);
    REQUIRE(near(p.x, 0.0f));
    REQUIRE(near(p.y, 0.0f));
    const Point q = vp.toDoc(g.offX + kViewMargin + 1920 * vp.pxScale(), g.offY + kViewMargin + 1080 * vp.pxScale());
    REQUIRE(near(q.x, 1920.0f, 0.01f));
    REQUIRE(near(q.y, 1080.0f, 0.01f));
}

