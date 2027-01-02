#pragma once
#include "io/litevector_read_group.hpp"
#include "core/text/flow.hpp"
#include "io/litevector_text.hpp"
#include "io/litevector_file.hpp"
#include "io/litevector_read_sections.hpp"
#include "io/litevector_read_shape.hpp"

// Reading and saving .litevector files; the writer is in litevector_file.hpp.
namespace litevector
{
// A document read from a stream, not yet in any drawing: the layers with all that
// is in them, and the artboards.
struct Loaded
{
    std::vector<Subtree> layers;
    std::vector<Artboard> artboards;
    std::vector<Guide> guides;
    std::vector<Paint> swatches;
    std::vector<SavedSelection> savedSelections;

    int width() const { return artboards.front().width; }
    int height() const { return artboards.front().height; }
    // Every shape in drawing order, whatever group or layer it is in.
    std::vector<Shape> shapes() const
    {
        std::vector<Shape> out;
        auto collect = [&](auto&& self, const Subtree& t) -> void
        {
            if (const Shape* s = std::get_if<Shape>(&t.content))
                out.push_back(*s);
            for (const Subtree& c : t.children)
                self(self, c);
        };
        for (const Subtree& t : layers)
            collect(collect, t);
        return out;
    }
};

namespace detail
{

// A name: its length, then that many bytes. No control characters.
inline bool readName(textnum::TokenReader& t, std::string& name)
{
    std::size_t n = 0;
    return t.readSize(n) && n <= kMaxNameBytes && t.readBytes(n, name) && validName(name);
}

// The most nodes a file may hold; more is refused, so a damaged file cannot ask
// for unbounded memory.
inline constexpr std::size_t kMaxNodes = 5'000'000;

// A node and everything under it. `parent` is what it is read into, so that a
// shape in a shape, or a layer in a group, is refused (the rule in canContain).
inline bool readNode(textnum::TokenReader& t, const NodeContent& parent, int depth, std::size_t& budget, Subtree& out)
{
    if (depth > kMaxDepth || budget == 0)
        return false;
    --budget;
    std::string_view word;
    if (!t.next(word) || word.size() != 1)
        return false;
    char kind = word[0];
    int blend = 0;
    GroupWords group;
    if (!readGroupWords(t, word, kind, out.info, group))
        return false;
    if (kind == 'B') // the blend mode of the shape or group that follows
    {
        if (!t.readInt(blend) || blend < 1 || blend >= kBlendModeCount || !t.next(word) || word.size() != 1)
            return false;
        kind = word[0];
        if (kind != 'S' && kind != 'M' && kind != 'G' && kind != 'H' && kind != 'T' && kind != 'F')
            return false;
    }
    std::optional<TextObject> text;
    if (kind == 'T' || kind == 'F') // what the shape that follows was typed as
    {
        if (!readText(t, text.emplace(), kind == 'F') || !t.next(word) || word.size() != 1)
            return false;
        kind = word[0];
        if (kind != 'S' && kind != 'M')
            return false;
    }
    if (!readFlag(t, out.info.visible) || !readFlag(t, out.info.locked) || !readName(t, out.info.name))
        return false;
    if (kind == 'S' || kind == 'M') // M: a shape that is its group's clipping mask
    {
        Shape s;
        if (!readShape(t, s))
            return false;
        s.clipping = kind == 'M';
        s.style.blend = static_cast<BlendMode>(blend);
        if (text)
        {
            // Marks the letters as current, so they are not laid out again here
            // (the font may be missing).
            text->outlines = text->flow == TextFlow::Point ? outlineHash(s.subpaths) : frameKey(s, *text);
            s.text = std::move(text);
        }
        out.content = std::move(s);
    }
    else if (kind == 'L')
        out.content = Layer{};
    else if (kind == 'Y') // a layer with its options
    {
        int r = 0, g = 0, b = 0;
        Layer layer;
        if (!t.readInt(r) || !t.readInt(g) || !t.readInt(b) || std::min({r, g, b}) < 0 || std::max({r, g, b}) > 255 ||
            !readFlag(t, layer.printable) || !readFlag(t, layer.isTemplate) || !readFlag(t, layer.dim))
            return false;
        layer.color = Rgba8{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)};
        out.content = layer;
    }
    else if (kind == 'G')
        out.content = Group{1.0f, static_cast<BlendMode>(blend)};
    else if (kind == 'H') // a see-through group: its opacity comes first
    {
        Group g;
        g.blend = static_cast<BlendMode>(blend);
        if (!t.readReal(g.opacity) || !(g.opacity >= 0.0f && g.opacity < 1.0f))
            return false;
        out.content = g;
    }
    else
        return false;
    if (!markGroup(out.content, group) || !canContain(parent, out.content))
        return false;
    if (isShape(out.content))
        return true;
    std::size_t count = 0;
    if (!t.readSize(count) || (isGroup(out.content) && count == 0))
        return false;
    out.children.reserve(std::min<std::size_t>(count, 4096)); // don't trust the count
    for (std::size_t i = 0; i < count; ++i)
    {
        Subtree child;
        if (!readNode(t, out.content, depth + 1, budget, child))
            return false;
        out.children.push_back(std::move(child));
    }
    return true;
}

inline bool readArtboard(textnum::TokenReader& t, Artboard& a)
{
    constexpr int kFar = 10'000'000;
    if (!t.readInt(a.x) || !t.readInt(a.y) || !t.readInt(a.width) || !t.readInt(a.height) || !readName(t, a.name))
        return false;
    const auto near = [](int v) { return v >= -kFar && v <= kFar; };
    return near(a.x) && near(a.y) && a.width >= kMinPageSize && a.width <= kMaxPageSize && a.height >= kMinPageSize &&
           a.height <= kMaxPageSize;
}
} // namespace detail

// Reads a whole document, or nothing: an empty result means the stream is not a
// valid file, and nothing else is touched. Pure (no drawing, no globals), so it
// can run on a worker thread; the caller applies the result on the UI thread.
// Numbers are read strictly (see textnum::TokenReader), and the file must be
// exactly what its counts say: it cannot stop inside its last number, and
// nothing but whitespace may follow the last node. (A count that is too small or
// a missing word would otherwise open as a smaller picture, and saving it would
// replace the original.)
inline std::optional<Loaded> parse(std::istream& in)
{
    textnum::TokenReader tokens(in);

    std::string_view magic;
    if (!tokens.next(magic))
        return std::nullopt;
    const int version = detail::versionOf(magic);
    if (version < kOldestVersion || version > kCurrentVersion)
        return std::nullopt; // not a LiteVector file, or one from a newer LiteVector

    Loaded loaded;
    std::size_t artboardCount = 0;
    if (!tokens.readSize(artboardCount) || artboardCount < 1 || artboardCount > 1024)
        return std::nullopt;
    for (std::size_t i = 0; i < artboardCount; ++i)
    {
        Artboard a;
        if (!detail::readArtboard(tokens, a))
            return std::nullopt;
        loaded.artboards.push_back(std::move(a));
    }

    std::size_t layerCount = 0;
    if (!tokens.readSize(layerCount) || layerCount < 1)
        return std::nullopt;
    const NodeContent root = Root{};
    std::size_t budget = detail::kMaxNodes;
    loaded.layers.reserve(std::min<std::size_t>(layerCount, 4096)); // don't trust the count
    for (std::size_t i = 0; i < layerCount; ++i)
    {
        Subtree layer;
        if (!detail::readNode(tokens, root, 1, budget, layer))
            return std::nullopt;
        loaded.layers.push_back(std::move(layer));
    }

    NodeId last = 1; // the root; every node read gets the next number
    const auto count = [&last](const auto& self, const Subtree& t) -> void
    {
        ++last;
        for (const Subtree& child : t.children)
            self(self, child);
    };
    for (const Subtree& layer : loaded.layers)
        count(count, layer);
    if (!detail::readSections(tokens, loaded.guides, loaded.swatches, loaded.savedSelections, last, detail::readName))
        return std::nullopt;

    // A file cut off inside its last number would still read as a number, and
    // more data than the counts allow means a count is wrong.
    if (!tokens.lastTokenTerminated() || !tokens.atEnd())
        return std::nullopt;
    return loaded;
}

// Replaces `drawing` only if the whole stream parses.
inline bool read(std::istream& in, Drawing& drawing)
{
    std::optional<Loaded> loaded = parse(in);
    if (!loaded)
        return false;
    drawing.setDocument(std::move(loaded->layers), std::move(loaded->artboards), std::move(loaded->guides), std::move(loaded->swatches),
                        std::move(loaded->savedSelections));
    return true;
}

namespace detail
{
// Writes to "<path>.tmp" and renames it over `path`; `writeTo(ostream&)` makes
// the bytes. Shared by every save() so they cannot drift apart.
template <class WriteTo>
bool saveAtomically(const std::string& path, WriteTo writeTo)
{
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;
        writeTo(out);
        out.flush();
        if (!out)
        {
            out.close();
            std::error_code ignore;
            std::filesystem::remove(tmp, ignore);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec)
    {
        std::error_code ignore;
        std::filesystem::remove(tmp, ignore);
        return false;
    }
    return true;
}
} // namespace detail

// Writes to "<path>.tmp" and renames it over `path`, so a failed or interrupted
// save never leaves a half-written file where the old one was. False if the file
// could not be written (the old file, if any, is untouched). The snapshot form
// touches nothing shared, so it is the one a worker thread runs.
inline bool save(const Drawing& drawing, const std::string& path)
{
    return detail::saveAtomically(path, [&](std::ostream& out) { write(out, drawing); });
}
inline bool save(const DrawingSnapshot& snapshot, const std::string& path)
{
    return detail::saveAtomically(path, [&](std::ostream& out) { write(out, snapshot); });
}

// Reads the file at `path`, or nothing when it is missing or not a valid file.
// Pure like parse(): safe on a worker thread.
inline std::optional<Loaded> loadFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;
    return parse(in);
}

inline bool load(Drawing& drawing, const std::string& path)
{
    std::optional<Loaded> loaded = loadFile(path);
    if (!loaded)
        return false;
    drawing.setDocument(std::move(loaded->layers), std::move(loaded->artboards), std::move(loaded->guides), std::move(loaded->swatches),
                        std::move(loaded->savedSelections));
    return true;
}
} // namespace litevector
