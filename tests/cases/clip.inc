// Clipping masks.

namespace
{
struct ClipRig
{
    AppState state;
    NodeId art = 0, mask = 0;
    ClipRig()
    {
        art = state.drawing.addShape(testRect(0, 0, 100, 100));
        mask = state.drawing.addShape(testRect(20, 20, 40, 40));
        state.selection.set({art, mask});
    }
    NodeId clip()
    {
        editcmd::makeClip(state);
        return state.selection.ids().empty() ? 0 : *state.selection.ids().begin();
    }
    const Document& doc() const { return state.drawing.document(); }
    bool marked(NodeId id) const { return state.drawing.find(id)->clipping; }
};
std::string clipFile(const Drawing& d)
{
    std::ostringstream out;
    litevector::write(out, d);
    return out.str();
}
} // namespace

TEST_CASE("The top object becomes the mask of a clip group, in one step", "[clip]")
{
    ClipRig r;
    const NodeId group = r.clip();
    REQUIRE(isGroup(findNode(r.doc(), group)->content));
    CHECK(r.marked(r.mask));
    CHECK_FALSE(r.marked(r.art));
    CHECK(isClipMask(r.doc(), r.mask));
    CHECK_FALSE(validateDocument(r.doc()));

    const auto steps = paintSteps(r.doc());
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].kind == PaintStep::Kind::ClipBegin);
    CHECK(steps[0].shape->id == r.mask);
    CHECK(steps[1].shape->id == r.art);
    CHECK(steps[2].kind == PaintStep::Kind::ClipEnd);

    REQUIRE(r.state.undo());
    CHECK_FALSE(r.marked(r.mask));
    CHECK(paintSteps(r.doc()).size() == 2);
    REQUIRE(r.state.redo());
    CHECK(r.marked(r.mask));
}

TEST_CASE("Release and Ungroup make the mask an ordinary shape again", "[clip]")
{
    ClipRig r;
    const NodeId group = r.clip();
    CHECK(editcmd::canReleaseClip(r.state));
    editcmd::releaseClip(r.state);
    CHECK_FALSE(r.marked(r.mask));
    CHECK(findNode(r.doc(), group));
    CHECK_FALSE(editcmd::canReleaseClip(r.state));
    REQUIRE(r.state.undo());
    CHECK(r.marked(r.mask));

    r.state.selection.set({group});
    editcmd::ungroup(r.state);
    CHECK_FALSE(r.marked(r.mask));
    REQUIRE(r.state.undo());
    CHECK(r.marked(r.mask));
}

TEST_CASE("A group cannot be the mask", "[clip]")
{
    ClipRig r;
    const NodeId a = r.state.drawing.addShape(testRect(0, 0, 5, 5));
    const NodeId b = r.state.drawing.addShape(testRect(0, 0, 5, 5));
    const NodeId top = r.state.drawing.group({a, b});
    r.state.selection.set({r.art, top});
    const unsigned before = r.state.drawing.revision();
    editcmd::makeClip(r.state);
    CHECK(r.state.drawing.revision() == before);
    CHECK_FALSE(r.state.notice.current().empty());
}

TEST_CASE("Only what the mask lets through can be picked", "[clip][hit]")
{
    ClipRig r;
    r.clip();
    const Drawing& d = r.state.drawing;
    CHECK(hitShape(d, {30, 30}, 1.0) == r.art);
    CHECK_FALSE(hitShape(d, {80, 80}, 1.0));
    CHECK(hitShape(d, {20, 30}, 1.0) == r.mask); // on the mask's line
    CHECK(hitShape(d, {80, 0}, 1.0, HitMode::Outline) == r.art);
}

TEST_CASE("A hidden or deleted mask cuts nothing away", "[clip]")
{
    ClipRig r;
    r.clip();
    r.state.drawing.setNodeFlags(r.mask, false, std::nullopt);
    CHECK(paintSteps(r.doc()).size() == 1);
    CHECK(hitShape(r.state.drawing, {80, 80}, 1.0) == r.art);
    r.state.undo();
    r.state.drawing.removeShapes({r.mask});
    CHECK(paintSteps(r.doc()).size() == 1);
}

TEST_CASE("A mask pasted or duplicated on its own is not a mask", "[clip][clipboard]")
{
    ClipRig r;
    const NodeId group = r.clip();
    r.state.selection.set({r.mask});
    editcmd::duplicate(r.state);
    for (NodeId id : r.state.selection.ids())
        CHECK_FALSE(r.marked(id));

    r.state.selection.set({group});
    editcmd::duplicate(r.state); // a whole clip group stays one
    for (NodeId id : r.state.selection.ids())
        CHECK(clipMaskOf(r.doc(), *findNode(r.doc(), id)));
}

TEST_CASE("Clipping masks are saved and exported", "[clip][io][svg]")
{
    ClipRig r;
    r.clip();
    const std::string text = clipFile(r.state.drawing);
    CHECK(text.find("\nM 1 1 ") == std::string::npos);
    CHECK(text.find("\nM 1 0 ") != std::string::npos);

    Drawing back;
    std::istringstream in(text);
    REQUIRE(litevector::read(in, back));
    CHECK(clipFile(back) == text);
    CHECK(paintSteps(back.document()).size() == 3);

    const std::string out = svg::toString(r.state.drawing);
    const auto clip = out.find("<clipPath id=\"clip0\"><path d=\"M20 20");
    const auto open = out.find("<g clip-path=\"url(#clip0)\">");
    const auto art = out.find("<path d=\"M0 0");
    const auto close = out.find("</g>");
    REQUIRE(close != std::string::npos);
    CHECK(clip < open);
    CHECK(open < art);
    CHECK(art < close);
}

namespace
{
float opacityOf(const Document& doc, NodeId group) { return std::get<Group>(findNode(doc, group)->content).opacity; }
} // namespace

TEST_CASE("The Opacity slider fades a selected group as one, in one step per drag", "[opacity]")
{
    ClipRig r;
    const NodeId group = r.state.drawing.group({r.art, r.mask});
    r.state.selection.set({group});

    styleedit::beginGesture(r.state);
    styleedit::setOpacity(r.state, r.state, 0.8f);
    styleedit::setOpacity(r.state, r.state, 0.5f);
    CHECK(styleedit::shownOpacity(r.state, r.state) == 0.5f);
    styleedit::endGesture(r.state);

    CHECK(opacityOf(r.doc(), group) == 0.5f);
    CHECK(r.state.drawing.find(r.art)->style.opacity == 1.0f);
    CHECK(r.state.style.opacity == 1.0f);
    CHECK_FALSE(validateDocument(r.doc()));
    REQUIRE(r.state.undo());
    CHECK(opacityOf(r.doc(), group) == 1.0f);
    REQUIRE(r.state.redo());
    CHECK(opacityOf(r.doc(), group) == 0.5f);

    styleedit::setOpacity(r.state, r.state, 0.25f); // outside a drag
    REQUIRE(r.state.undo());
    CHECK(opacityOf(r.doc(), group) == 0.5f);
}

TEST_CASE("A cancelled drag puts a group's opacity back", "[opacity]")
{
    ClipRig r;
    const NodeId group = r.state.drawing.group({r.art, r.mask});
    r.state.selection.set({group});
    styleedit::beginGesture(r.state);
    styleedit::setOpacity(r.state, r.state, 0.2f);
    r.state.drawing.cancelEdit();
    CHECK(opacityOf(r.doc(), group) == 1.0f);
}

TEST_CASE("With a lone shape in the selection, Opacity is the shapes' own", "[opacity]")
{
    ClipRig r;
    const NodeId group = r.state.drawing.group({r.art, r.mask});
    const NodeId loose = r.state.drawing.addShape(testRect(0, 0, 5, 5));
    r.state.selection.set({group, loose});
    styleedit::setOpacity(r.state, r.state, 0.5f);
    CHECK(opacityOf(r.doc(), group) == 1.0f);
    CHECK(r.state.drawing.find(loose)->style.opacity == 0.5f);
    CHECK(r.state.drawing.find(r.art)->style.opacity == 0.5f);
}

TEST_CASE("Group opacity is painted around the clip, saved, copied and exported", "[opacity][clip][io][svg]")
{
    ClipRig r;
    const NodeId group = r.clip();
    r.state.drawing.setGroupOpacity({group}, 0.5f);

    const auto steps = paintSteps(r.doc());
    REQUIRE(steps.size() == 5);
    CHECK(steps[0].kind == PaintStep::Kind::LayerBegin);
    CHECK(steps[0].opacity == 0.5f);
    CHECK(steps[1].kind == PaintStep::Kind::ClipBegin);
    CHECK(steps[4].kind == PaintStep::Kind::LayerEnd);

    const std::string text = clipFile(r.state.drawing);
    CHECK(text.find("\nH 1 0 ") != std::string::npos);
    Drawing back;
    std::istringstream in(text);
    REQUIRE(litevector::read(in, back));
    CHECK(clipFile(back) == text);

    CHECK(svg::toString(r.state.drawing).find("<g opacity=\"0.5\">") != std::string::npos);

    editcmd::duplicate(r.state);
    for (NodeId id : r.state.selection.ids())
        CHECK(opacityOf(r.doc(), id) == 0.5f);
}

TEST_CASE("A bad group opacity is refused", "[opacity][io]")
{
    ClipRig r;
    const NodeId group = r.state.drawing.group({r.art, r.mask});
    r.state.drawing.setGroupOpacity({group}, 0.5f);
    const std::string text = clipFile(r.state.drawing);
    const std::size_t at = text.find(" 0.5 2");
    REQUIRE(at != std::string::npos);
    for (const char* bad : {" 1 2", " -0.1 2", " nan 2", " x 2"})
    {
        std::string broken = text;
        broken.replace(at, 6, bad);
        std::istringstream in(broken);
        INFO(bad);
        CHECK_FALSE(litevector::parse(in));
    }
}

TEST_CASE("The Blend menu sets the mode of shapes, or of selected groups as one", "[blend]")
{
    ClipRig r;
    styleedit::setBlend(r.state, r.state, BlendMode::Multiply); // two loose shapes
    CHECK(r.state.drawing.find(r.art)->style.blend == BlendMode::Multiply);
    REQUIRE(r.state.undo());
    CHECK(r.state.drawing.find(r.art)->style.blend == BlendMode::Normal);

    const NodeId group = r.state.drawing.group({r.art, r.mask});
    r.state.selection.set({group});
    styleedit::setBlend(r.state, r.state, BlendMode::Screen);
    CHECK(std::get<Group>(findNode(r.doc(), group)->content).blend == BlendMode::Screen);
    CHECK(r.state.drawing.find(r.art)->style.blend == BlendMode::Normal);
    CHECK(styleedit::shownBlend(r.state, r.state) == BlendMode::Screen);
    REQUIRE(r.state.undo());
    CHECK(std::get<Group>(findNode(r.doc(), group)->content).blend == BlendMode::Normal);
}

TEST_CASE("A picture that blends is one layer, and so is a clip group that holds a blend", "[blend][clip]")
{
    ClipRig r;
    const NodeId group = r.clip();
    CHECK(paintSteps(r.doc()).size() == 3); // no blend, no layer

    Shape art = *r.state.drawing.find(r.art);
    art.style.blend = BlendMode::Darken;
    r.state.drawing.replaceShapes({art});
    const auto steps = paintSteps(r.doc());
    REQUIRE(steps.size() == 7);
    CHECK(steps[0].kind == PaintStep::Kind::LayerBegin); // the picture
    CHECK(steps[1].kind == PaintStep::Kind::LayerBegin); // the clip group
    CHECK(steps[2].kind == PaintStep::Kind::ClipBegin);

    r.state.drawing.setGroupBlend({group}, BlendMode::Overlay);
    CHECK(paintSteps(r.doc())[1].blend == BlendMode::Overlay);
}

TEST_CASE("Blend modes are saved and exported", "[blend][io][svg]")
{
    ClipRig r;
    Shape art = *r.state.drawing.find(r.art);
    art.style.blend = BlendMode::ColorBurn;
    r.state.drawing.replaceShapes({art});
    const NodeId group = r.clip();
    r.state.drawing.setGroupBlend({group}, BlendMode::Exclusion);
    for (const float opacity : {1.0f, 0.5f})
    {
        r.state.drawing.setGroupOpacity({group}, opacity);
        const std::string text = clipFile(r.state.drawing);
        CHECK(text.find(opacity < 1.0f ? "\nB 11 H " : "\nB 11 G ") != std::string::npos);
        CHECK(text.find("\nB 7 S ") != std::string::npos);
        Drawing back;
        std::istringstream in(text);
        REQUIRE(litevector::read(in, back));
        CHECK(clipFile(back) == text);
    }
    const std::string out = svg::toString(r.state.drawing);
    CHECK(out.find("style=\"isolation:isolate\"") != std::string::npos);
    CHECK(out.find("<g opacity=\"0.5\" style=\"mix-blend-mode:exclusion\">") != std::string::npos);
    CHECK(out.find("style=\"mix-blend-mode:color-burn\"/>") != std::string::npos);
}

TEST_CASE("A bad blend mode in a file is refused", "[blend][io]")
{
    ClipRig r;
    Shape art = *r.state.drawing.find(r.art);
    art.style.blend = BlendMode::Multiply;
    r.state.drawing.replaceShapes({art});
    const std::string text = clipFile(r.state.drawing);
    const std::size_t at = text.find("\nB 1 S ");
    REQUIRE(at != std::string::npos);
    for (const char* bad : {"\nB 0 S ", "\nB 12 S ", "\nB x S ", "\nB 1 L ", "\nB 1 B 1 S "})
    {
        std::string broken = text;
        broken.replace(at, 7, bad);
        std::istringstream in(broken);
        INFO(bad);
        CHECK_FALSE(litevector::parse(in));
    }
}
