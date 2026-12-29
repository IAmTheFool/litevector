// Point text: the Text tool, what it writes into the document, and the file.

namespace
{
// Every character but a space or a newline is a box: half the size wide, its
// foot on the baseline. A line is `size` tall, the baseline at 0.8 of it.
class BoxFont final : public GlyphOutliner
{
public:
    TextOutlines outline(std::string_view text, const FontSpec& font) const override
    {
        TextOutlines out;
        out.firstBaseline = font.size * 0.8;
        const double w = font.size / 2;
        double x = 0, top = 0;
        for (std::size_t i = 0; i < text.size(); ++i)
        {
            if (isUtf8Continuation(text[i]))
                continue;
            if (text[i] == '\n')
            {
                x = 0;
                top += font.size;
                continue;
            }
            if (text[i] != ' ')
            {
                const double base = top + font.size * 0.8;
                Path box;
                for (const Point p : {Point{x, base - w}, Point{x + w, base - w}, Point{x + w, base}, Point{x, base}})
                    box.anchors.push_back(Anchor{p, {}, {}, false});
                box.closed = true;
                out.glyphs.push_back(PlacedGlyph{i, {x, base}, w, {box}});
            }
            x += w;
        }
        return out;
    }

    // One byte per character, for the tests of the caret.
    class Grid final : public TextGeometry
    {
    public:
        Grid(std::string text, double size) : text_(std::move(text)), size_(size) {}
        double firstBaseline() const override { return size_ * 0.8; }
        Bounds box() const override // as wide as its longest line
        {
            double widest = 0;
            for (std::size_t i = 0; i <= text_.size(); ++i)
                widest = std::max(widest, caret(i).x);
            return Bounds{0, 0, widest, size_ * static_cast<double>(1 + std::count(text_.begin(), text_.end(), '\n'))};
        }
        CaretBox caret(std::size_t at) const override
        {
            double x = 0, y = 0;
            for (std::size_t i = 0; i < at; ++i)
                if (text_[i] == '\n')
                    x = 0, y += size_;
                else
                    x += size_ / 2;
            return {x, y, size_};
        }
        std::size_t hit(Point p) const override
        {
            std::size_t best = 0;
            double score = 1e300;
            for (std::size_t i = 0; i <= text_.size(); ++i)
            {
                const CaretBox c = caret(i);
                const double d = std::abs(c.y + size_ / 2 - p.y) * 1000 + std::abs(c.x - p.x);
                if (d < score)
                    score = d, best = i;
            }
            return best;
        }
        std::vector<Bounds> highlight(std::size_t a, std::size_t b) const override
        {
            if (a == b)
                return {};
            const CaretBox from = caret(a), to = caret(b);
            return {Bounds{from.x, from.y, to.x, to.y + size_}};
        }
        std::size_t move(std::size_t from, CaretMove how, double x) const override
        {
            if (how == CaretMove::Left)
                return prevChar(text_, from);
            if (how == CaretMove::Right)
                return nextChar(text_, from);
            if (how == CaretMove::Up || how == CaretMove::Down)
                return hit({x, caret(from).y + size_ / 2 + (how == CaretMove::Up ? -size_ : size_)});
            return from;
        }

    private:
        std::string text_;
        double size_;
    };

    std::unique_ptr<TextGeometry> geometry(std::string_view text, const FontSpec& font) const override
    {
        return std::make_unique<Grid>(std::string(text), font.size);
    }
};

// Checked access, so a missing value fails the test (and clang-tidy can tell).
const TextObject& textIn(const Shape& s)
{
    const TextObject* text = textOf(s);
    REQUIRE(text != nullptr);
    return *text;
}

Bounds inkOf(const Shape& s) { return pathsBounds(s.subpaths).value_or(Bounds{}); }

struct TextRig
{
    BoxFont fonts;
    AppState state;
    TextRig()
    {
        state.fonts = &fonts;
        state.font.size = 20;
        state.selectTool(ToolId::Text);
    }
    void click(Point p, bool shift = false)
    {
        ToolContext ctx = state.toolContext();
        PointerInfo info;
        info.mods.shift = shift;
        state.currentTool().pointerDown(ctx, p, info);
        state.currentTool().pointerUp(ctx, p, info);
    }
    void type(const std::string& s)
    {
        for (const char c : s) // one keystroke at a time
            textcmd::type(state, std::string(1, c));
    }
    const Shape& only() const
    {
        REQUIRE(state.drawing.shapes().size() == 1);
        return state.drawing.shapes()[0];
    }
};
} // namespace

TEST_CASE("Text: typing makes one shape, on the baseline at the click", "[text]")
{
    TextRig r;
    r.click({100, 200});
    REQUIRE(r.state.drawing.shapes().empty()); // nothing until something is drawn
    r.type("ab c");
    const Shape& s = r.only();
    REQUIRE(isText(s));
    REQUIRE(textIn(s).text == "ab c");
    REQUIRE(s.subpaths.size() == 3);
    REQUIRE(inkOf(s).x0 == 100);
    REQUIRE(inkOf(s).y1 == 200);
    REQUIRE(s.style.fill);
    REQUIRE_FALSE(s.style.stroke); // the default style gives black letters
    REQUIRE(r.state.selection.has(s.id));
}

TEST_CASE("Text: a whole session is one undo step", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("hello");
    textcmd::key(r.state, TextKey::Backspace, false, false);
    REQUIRE(textIn(r.only()).text == "hell");
    REQUIRE(r.state.undo());
    REQUIRE(r.state.drawing.shapes().empty());
    REQUIRE_FALSE(r.state.drawing.canUndo());
    textcmd::sync(r.state);
    REQUIRE_FALSE(textcmd::editing(r.state));
    REQUIRE(r.state.redo());
    REQUIRE(textIn(r.only()).text == "hell");
}

TEST_CASE("Text: editing again is one more step, and emptying removes the shape", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("ab");
    r.state.finishTool();
    r.click({20, 95}); // past the b
    REQUIRE(textcmd::editing(r.state));
    r.type("cd");
    REQUIRE(textIn(r.only()).text == "abcd");
    REQUIRE(r.state.undo());
    REQUIRE(textIn(r.only()).text == "ab");
    textcmd::sync(r.state);
    textcmd::key(r.state, TextKey::SelectAll, false, false);
    textcmd::key(r.state, TextKey::Delete, false, false);
    REQUIRE(r.state.drawing.shapes().empty());
    textcmd::sync(r.state);
    REQUIRE(textcmd::editing(r.state));
    r.type("z");
    REQUIRE(textIn(r.only()).text == "z");
    REQUIRE(r.state.undo());
    REQUIRE(textIn(r.only()).text == "ab");
}

TEST_CASE("Text: lines, selection and the caret", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("abc");
    textcmd::key(r.state, TextKey::Enter, false, false);
    r.type("de");
    REQUIRE(textIn(r.only()).text == "abc\nde");
    textcmd::key(r.state, TextKey::Up, false, false);
    REQUIRE(textcmd::tool(r.state).caret() == 2);
    textcmd::key(r.state, TextKey::Left, true, false);
    REQUIRE(textcmd::tool(r.state).selectedText() == "b");
    r.type("X");
    REQUIRE(textIn(r.only()).text == "aXc\nde");
    ToolOverlay o;
    r.state.currentTool().overlay(o);
    REQUIRE(o.textCaret);
    REQUIRE(o.textCaret.value_or(std::pair<Point, Point>{}).first == Point{20, 84}); // the line's top: baseline - 0.8 size
}

TEST_CASE("Text: a new color starts a new undo step and is kept", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("a");
    Shape red = r.only();
    red.style.fill = Paint{Rgba8{255, 0, 0, 255}};
    r.state.drawing.replaceShapes({red});
    r.type("b");
    REQUIRE(r.only().style.fill == red.style.fill);
    REQUIRE(r.state.undo());
    REQUIRE(textIn(r.only()).text == "a");
    REQUIRE(r.only().style.fill == red.style.fill);
}

TEST_CASE("Text: moving keeps it text, editing a point does not", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("a");
    r.state.finishTool();
    Shape moved = r.only();
    transformShape(moved, Affine::translation({5, 7}));
    REQUIRE(isText(moved));
    REQUIRE(textIn(moved).placement == Affine::translation({5, 107}));
    Shape bent = moved;
    bent.subpaths[0].anchors[0].pos.x += 1;
    REQUIRE_FALSE(isText(bent));
}

TEST_CASE("Text: the font applies to a selected text, keeping its place", "[text]")
{
    TextRig r;
    r.click({0, 100});
    r.type("a");
    r.state.finishTool();
    r.state.selectTool(ToolId::Select);
    textcmd::changeFont(r.state, [](FontSpec& f) { f.size = 40; });
    REQUIRE(textIn(r.only()).font.size == 40);
    REQUIRE(inkOf(r.only()).x1 == 20);
    REQUIRE(inkOf(r.only()).y1 == 100);
    REQUIRE(r.state.font.size == 40);
}

TEST_CASE("Text: the file keeps the text, the font and the paths", "[text][file]")
{
    TextRig r;
    r.state.font.family = "A Font";
    r.state.font.italic = true;
    r.click({3.5, 100});
    r.type("a b");
    textcmd::key(r.state, TextKey::Enter, false, false);
    r.type("c");
    Shape blended = r.only();
    blended.style.blend = BlendMode::Multiply;
    r.state.drawing.replaceShapes({blended});

    std::stringstream file;
    litevector::write(file, r.state.drawing);
    const auto loaded = litevector::parse(file);
    if (!loaded)
    {
        FAIL("the file did not open");
        return;
    }
    Drawing back;
    back.setDocument(loaded->layers, loaded->artboards);
    REQUIRE(back.shapes().size() == 1);
    REQUIRE(isText(back.shapes()[0]));
    REQUIRE(back.shapes()[0].text == r.only().text);
    REQUIRE(back.shapes()[0].subpaths == r.only().subpaths);

    std::string bad = file.str();
    bad.replace(bad.find(" 400 1 "), 7, " 400 7 "); // italic is 0 or 1
    std::stringstream damaged(bad);
    REQUIRE_FALSE(litevector::parse(damaged));
}
