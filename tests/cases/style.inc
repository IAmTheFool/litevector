// ShapeStyle defaults, the slider maths, and styleedit: changing the look of new shapes
// and of the selection.

TEST_CASE("ShapeStyle defaults: white fill, dark stroke of 2, butt caps, full opacity", "[style]")
{
    const ShapeStyle s;
    REQUIRE(s.fill == Rgba8{255, 255, 255, 255});
    REQUIRE(s.stroke.has_value());
    REQUIRE(s.strokeWidth == 2.0f);
    REQUIRE(s.cap == StrokeCap::Butt);
    REQUIRE(s.join == StrokeJoin::Miter);
    REQUIRE(s.opacity == 1.0f);
}

TEST_CASE("The cap and join numbers are the file format's: never renumber", "[style][io]")
{
    REQUIRE(static_cast<int>(StrokeCap::Butt) == 0);
    REQUIRE(static_cast<int>(StrokeCap::Round) == 1);
    REQUIRE(static_cast<int>(StrokeCap::Square) == 2);
    REQUIRE(static_cast<int>(StrokeJoin::Miter) == 0);
    REQUIRE(static_cast<int>(StrokeJoin::Round) == 1);
    REQUIRE(static_cast<int>(StrokeJoin::Bevel) == 2);
}

TEST_CASE("The width slider is quadratic, rounds to halves and round trips", "[style][slider]")
{
    REQUIRE(sliderToWidth(0) == kMinStrokeWidth);
    REQUIRE(sliderToWidth(1) == kMaxStrokeWidth);
    REQUIRE(sliderToWidth(-3) == kMinStrokeWidth);
    REQUIRE(sliderToWidth(9) == kMaxStrokeWidth);
    REQUIRE(sliderToWidth(0.5f) < 30.0f); // the lower half holds the thin widths
    for (float w : {0.5f, 1.0f, 2.0f, 10.0f, 50.0f, 100.0f})
        REQUIRE(near(sliderToWidth(widthToSlider(w)), w, 0.5f));
    REQUIRE(std::fmod(sliderToWidth(0.37f) * 2.0f, 1.0f) == 0.0f);
}

TEST_CASE("The opacity slider rounds to whole percent and stays in range", "[style][slider]")
{
    REQUIRE(sliderToOpacity(1) == 1.0f);
    REQUIRE(sliderToOpacity(0) == kMinOpacity);
    REQUIRE(sliderToOpacity(5) == 1.0f);
    REQUIRE(near(opacityToSlider(sliderToOpacity(0.4f)), 0.4f, 0.01f));
    REQUIRE(near(sliderToOpacity(0.5f) * 100.0f, std::round(sliderToOpacity(0.5f) * 100.0f), 1e-3f));
}

TEST_CASE("steppedStrokeWidth lands on the step grid and holds at the ends", "[style]")
{
    REQUIRE(steppedStrokeWidth(1.0f, 1) == 1.5f);
    REQUIRE(steppedStrokeWidth(2.0f, 1) == 3.0f);
    REQUIRE(steppedStrokeWidth(2.0f, -1) == 1.5f);
    REQUIRE(steppedStrokeWidth(12.0f, 1) == 15.0f);
    REQUIRE(steppedStrokeWidth(12.0f, -1) == 10.0f);
    REQUIRE(steppedStrokeWidth(10.0f, -1) == 9.0f);
    REQUIRE(steppedStrokeWidth(kMinStrokeWidth, -1) == kMinStrokeWidth);
    REQUIRE(steppedStrokeWidth(kMaxStrokeWidth, 1) == kMaxStrokeWidth);
    REQUIRE(steppedStrokeWidth(7.0f, 0) == 7.0f);
}

namespace
{
struct StyleRig
{
    DocumentSession doc;
    ToolState tools;
    NodeId a = 0, b = 0;
    StyleRig()
    {
        a = doc.drawing.addShape(testRect(0, 0, 1, 1));
        b = doc.drawing.addShape(testRect(2, 2, 3, 3));
    }
};
} // namespace

TEST_CASE("With nothing selected a style change only changes the style new shapes get", "[styleedit]")
{
    StyleRig r;
    const unsigned rev = r.doc.drawing.revision();
    styleedit::setTargetColor(r.doc, r.tools, Rgba8{9, 9, 9, 255});
    REQUIRE(r.tools.style.fill == Rgba8{9, 9, 9, 255});
    REQUIRE(r.doc.drawing.revision() == rev); // no shape touched
    r.tools.target = ColorTarget::Stroke;
    styleedit::setTargetColor(r.doc, r.tools, std::nullopt);
    REQUIRE_FALSE(r.tools.style.stroke.has_value());
}

TEST_CASE("With a selection a style change applies to every selected shape in one step", "[styleedit]")
{
    StyleRig r;
    r.doc.selection.set({r.a, r.b});
    styleedit::setTargetColor(r.doc, r.tools, Rgba8{1, 2, 3, 255});
    REQUIRE(r.doc.drawing.find(r.a)->style.fill == Rgba8{1, 2, 3, 255});
    REQUIRE(r.doc.drawing.find(r.b)->style.fill == Rgba8{1, 2, 3, 255});
    r.doc.drawing.undo();
    REQUIRE(r.doc.drawing.find(r.a)->style.fill == Rgba8{255, 255, 255, 255});
    REQUIRE(r.doc.drawing.find(r.b)->style.fill == Rgba8{255, 255, 255, 255});
}

TEST_CASE("The color target decides between fill and stroke", "[styleedit]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    r.tools.target = ColorTarget::Stroke;
    styleedit::setTargetColor(r.doc, r.tools, Rgba8{5, 5, 5, 255});
    REQUIRE(r.doc.drawing.find(r.a)->style.stroke == Rgba8{5, 5, 5, 255});
    REQUIRE(r.doc.drawing.find(r.a)->style.fill == Rgba8{255, 255, 255, 255});
    REQUIRE(r.doc.drawing.find(r.b)->style.stroke != Rgba8{5, 5, 5, 255}); // not selected
}

TEST_CASE("A gesture makes one undo step out of many changes", "[styleedit][gesture]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    styleedit::beginGesture(r.doc);
    for (int w = 3; w <= 9; ++w)
        styleedit::setStrokeWidth(r.doc, r.tools, static_cast<float>(w));
    REQUIRE(r.doc.drawing.find(r.a)->style.strokeWidth == 9.0f); // visible live
    REQUIRE_FALSE(r.doc.drawing.canUndo());
    styleedit::endGesture(r.doc);
    r.doc.drawing.undo();
    REQUIRE(r.doc.drawing.find(r.a)->style.strokeWidth == 2.0f); // straight back, one step
}

TEST_CASE("Colors are remembered when applied, once per gesture", "[styleedit][recent]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    styleedit::beginGesture(r.doc);
    for (uint8_t v = 10; v < 20; ++v)
        styleedit::setTargetColor(r.doc, r.tools, Rgba8{v, 0, 0, 255});
    REQUIRE(r.tools.recentColors.colors().empty()); // a drag leaves no trail
    styleedit::endGesture(r.doc);
    styleedit::rememberTargetColor(r.tools);        // what the picker does when the drag ends
    REQUIRE(r.tools.recentColors.colors().size() == 1);
    REQUIRE(r.tools.recentColors.colors()[0] == Rgba8{19, 0, 0, 255});
    styleedit::setTargetColor(r.doc, r.tools, Rgba8{1, 1, 1, 255}); // a click on a swatch
    REQUIRE(r.tools.recentColors.colors()[0] == Rgba8{1, 1, 1, 255});
}

TEST_CASE("Width, opacity, cap and join are clamped and applied", "[styleedit]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    styleedit::setStrokeWidth(r.doc, r.tools, 5000);
    REQUIRE(r.doc.drawing.find(r.a)->style.strokeWidth == kMaxStrokeWidth);
    styleedit::setOpacity(r.doc, r.tools, 0.0f);
    REQUIRE(r.doc.drawing.find(r.a)->style.opacity == kMinOpacity);
    styleedit::setCap(r.doc, r.tools, StrokeCap::Round);
    styleedit::setJoin(r.doc, r.tools, StrokeJoin::Bevel);
    REQUIRE(r.doc.drawing.find(r.a)->style.cap == StrokeCap::Round);
    REQUIRE(r.doc.drawing.find(r.a)->style.join == StrokeJoin::Bevel);
    REQUIRE(r.tools.style.cap == StrokeCap::Round);
}

TEST_CASE("Shapes keep their own differences when only one property changes", "[styleedit]")
{
    StyleRig r;
    Shape red = *r.doc.drawing.find(r.a);
    red.style.fill = Rgba8{255, 0, 0, 255};
    r.doc.drawing.replaceShapes({red});
    r.doc.selection.set({r.a, r.b});
    styleedit::setStrokeWidth(r.doc, r.tools, 7);
    REQUIRE(r.doc.drawing.find(r.a)->style.fill == Rgba8{255, 0, 0, 255}); // still red
    REQUIRE(r.doc.drawing.find(r.b)->style.fill == Rgba8{255, 255, 255, 255});
    REQUIRE(r.doc.drawing.find(r.a)->style.strokeWidth == 7.0f);
}

TEST_CASE("stepStrokeWidth, swap and the none button", "[styleedit]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    styleedit::stepStrokeWidth(r.doc, r.tools, 1);
    REQUIRE(r.doc.drawing.find(r.a)->style.strokeWidth == 3.0f);

    styleedit::swapFillAndStroke(r.doc, r.tools);
    REQUIRE(r.doc.drawing.find(r.a)->style.fill == Rgba8{20, 20, 20, 255});
    REQUIRE(r.doc.drawing.find(r.a)->style.stroke == Rgba8{255, 255, 255, 255});

    styleedit::toggleTargetNone(r.doc, r.tools); // fill is a color: becomes none
    REQUIRE_FALSE(r.doc.drawing.find(r.a)->style.fill.has_value());
    styleedit::toggleTargetNone(r.doc, r.tools); // and back to a color
    REQUIRE(r.doc.drawing.find(r.a)->style.fill == kPalette[0]);
}

TEST_CASE("syncFromSelection copies the first selected shape's style, and only when something changed", "[styleedit][sync]")
{
    StyleRig r;
    Shape s = *r.doc.drawing.find(r.b);
    s.style.strokeWidth = 11;
    s.style.fill = Rgba8{7, 7, 7, 255};
    r.doc.drawing.replaceShapes({s});

    styleedit::syncFromSelection(r.doc, r.tools);
    REQUIRE(r.tools.style.strokeWidth == 2.0f); // nothing selected: the style is left alone
    r.doc.selection.only(r.b);
    styleedit::syncFromSelection(r.doc, r.tools);
    REQUIRE(r.tools.style.strokeWidth == 11.0f);
    REQUIRE(r.tools.style.fill == Rgba8{7, 7, 7, 255});

    r.tools.style.strokeWidth = 4; // a change in the style alone...
    styleedit::syncFromSelection(r.doc, r.tools);
    REQUIRE(r.tools.style.strokeWidth == 4.0f); // ...is not overwritten: nothing changed
}

TEST_CASE("syncFromSelection does nothing during a gesture", "[styleedit][sync]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    styleedit::beginGesture(r.doc);
    r.tools.style.strokeWidth = 33;
    styleedit::syncFromSelection(r.doc, r.tools);
    REQUIRE(r.tools.style.strokeWidth == 33.0f);
    styleedit::endGesture(r.doc);
}

TEST_CASE("syncFromSelection follows an undo", "[styleedit][sync]")
{
    StyleRig r;
    r.doc.selection.only(r.a);
    styleedit::setStrokeWidth(r.doc, r.tools, 9);
    styleedit::syncFromSelection(r.doc, r.tools);
    r.doc.drawing.undo();
    styleedit::syncFromSelection(r.doc, r.tools);
    REQUIRE(r.tools.style.strokeWidth == 2.0f);
}

TEST_CASE("Dash, gap and miter limit are clamped and change the selection", "[style]")
{
    const ShapeStyle plain;
    REQUIRE(plain.dash == 0.0f);
    REQUIRE(plain.miterLimit == 4.0f);
    ShapeStyle dashed;
    dashed.dash = 6;
    REQUIRE(dashGapOf(dashed) == 6.0f); // no gap given: the same as the dash
    dashed.gap = 2;
    REQUIRE(dashGapOf(dashed) == 2.0f);

    REQUIRE(sliderToDash(0) == 0.0f);
    REQUIRE(sliderToDash(1) == kMaxDash);
    REQUIRE(sliderToDash(dashToSlider(12.5f)) == 12.5f);
    REQUIRE(sliderToMiterLimit(0) == kMinMiterLimit);
    REQUIRE(sliderToMiterLimit(1) == kMaxMiterLimit);
    REQUIRE(sliderToMiterLimit(miterLimitToSlider(4)) == 4.0f);
}

TEST_CASE("Alpha changes only the alpha, each shape keeping its color", "[style]")
{
    DocumentSession doc;
    ToolState tools;
    Shape red = testRect(0, 0, 1, 1), none = testRect(2, 2, 3, 3);
    red.style.fill = Rgba8{255, 0, 0, 255};
    none.style.fill.reset();
    const auto ids = doc.drawing.addShapes({red, none});
    doc.selection.set(ids);
    styleedit::setTargetAlpha(doc, tools, 128);
    REQUIRE(doc.drawing.find(ids[0])->style.fill == Rgba8{255, 0, 0, 128});
    REQUIRE_FALSE(doc.drawing.find(ids[1])->style.fill.has_value());
    styleedit::setDash(doc, tools, 500);
    REQUIRE(doc.drawing.find(ids[1])->style.dash == kMaxDash);
}
