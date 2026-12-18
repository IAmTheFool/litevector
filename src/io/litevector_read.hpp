#pragma once
#include "io/litevector_file.hpp"

// Reading and saving .litevector files; the writer is in litevector_file.hpp.
namespace litevector
{
// A document read from a stream, not yet in any drawing.
struct Loaded
{
    std::vector<Shape> shapes;
    int width = 0;
    int height = 0;
};

namespace detail
{
// A 0/1 flag.
inline bool readFlag(textnum::TokenReader& t, bool& v)
{
    int n = 0;
    if (!t.readInt(n) || (n != 0 && n != 1))
        return false;
    v = n == 1;
    return true;
}

// A flag and four channels; the channels are clamped to 0..255.
inline bool readColor(textnum::TokenReader& t, std::optional<Rgba8>& out)
{
    bool has = false;
    int c[4] = {0, 0, 0, 255};
    if (!readFlag(t, has) || !t.readInt(c[0]) || !t.readInt(c[1]) || !t.readInt(c[2]) || !t.readInt(c[3]))
        return false;
    auto byte = [](int v) { return static_cast<uint8_t>(std::clamp(v, 0, 255)); };
    out = has ? std::optional<Rgba8>(Rgba8{byte(c[0]), byte(c[1]), byte(c[2]), byte(c[3])}) : std::nullopt;
    return true;
}

inline bool readAnchor(textnum::TokenReader& t, Anchor& a)
{
    return t.readReal(a.pos.x) && t.readReal(a.pos.y) && t.readReal(a.in.x) && t.readReal(a.in.y) &&
           t.readReal(a.out.x) && t.readReal(a.out.y) && readFlag(t, a.smooth);
}

inline bool readPath(textnum::TokenReader& t, Path& path)
{
    std::size_t anchorCount = 0;
    if (!readFlag(t, path.closed) || !t.readSize(anchorCount))
        return false;
    path.anchors.reserve(std::min<std::size_t>(anchorCount, 65536)); // don't trust the count
    for (std::size_t i = 0; i < anchorCount; ++i)
    {
        Anchor a;
        if (!readAnchor(t, a))
            return false;
        path.anchors.push_back(a);
    }
    return true;
}

inline bool readShape(textnum::TokenReader& t, Shape& s)
{
    int group = 0, rule = 0, cap = 0, join = 0;
    std::size_t pathCount = 0;
    float opacity = 1.0f;
    if (!t.readInt(group) || group < 0 || !t.readInt(rule) || !readColor(t, s.style.fill) ||
        !readColor(t, s.style.stroke) || !t.readReal(s.style.strokeWidth) || s.style.strokeWidth < 0.0f ||
        !t.readInt(cap) || !t.readInt(join) || !t.readReal(opacity) || !t.readSize(pathCount))
        return false;
    if (rule < 0 || rule > 1 || cap < 0 || cap > 2 || join < 0 || join > 2)
        return false; // a value this version does not know: refuse, never guess
    s.group = static_cast<std::uint32_t>(group);
    s.fillRule = static_cast<ShapeFillRule>(rule);
    s.style.cap = static_cast<StrokeCap>(cap);
    s.style.join = static_cast<StrokeJoin>(join);
    s.style.opacity = std::clamp(opacity, 0.0f, 1.0f);
    s.subpaths.reserve(std::min<std::size_t>(pathCount, 4096)); // don't trust the count
    for (std::size_t i = 0; i < pathCount; ++i)
    {
        Path path;
        if (!readPath(t, path))
            return false;
        s.subpaths.push_back(std::move(path));
    }
    return true;
}
} // namespace detail

// Reads a whole document, or nothing: an empty result means the stream is not a
// valid file, and nothing else is touched. Pure (no drawing, no globals), so it
// can run on a worker thread; the caller applies the result on the UI thread.
// Numbers are read strictly (see textnum::TokenReader), and the file must be
// exactly what its counts say: it cannot stop inside its last number, and
// nothing but whitespace may follow the last shape. (A count that is too small or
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

    int pageW = 0, pageH = 0;
    if (!tokens.readInt(pageW) || !tokens.readInt(pageH))
        return std::nullopt;
    if (pageW < kMinPageSize || pageW > kMaxPageSize || pageH < kMinPageSize || pageH > kMaxPageSize)
        return std::nullopt;

    std::size_t shapeCount = 0;
    if (!tokens.readSize(shapeCount))
        return std::nullopt;

    std::vector<Shape> loaded;
    loaded.reserve(std::min<std::size_t>(shapeCount, 4096)); // don't trust the count
    for (std::size_t i = 0; i < shapeCount; ++i)
    {
        Shape s;
        if (!detail::readShape(tokens, s))
            return std::nullopt;
        loaded.push_back(std::move(s));
    }

    // A file cut off inside its last number would still read as a number, and
    // more data than the counts allow means a count is wrong.
    if (!tokens.lastTokenTerminated() || !tokens.atEnd())
        return std::nullopt;
    return Loaded{std::move(loaded), pageW, pageH};
}

// Replaces `drawing` only if the whole stream parses.
inline bool read(std::istream& in, Drawing& drawing)
{
    std::optional<Loaded> loaded = parse(in);
    if (!loaded)
        return false;
    drawing.setDocument(std::move(loaded->shapes), loaded->width, loaded->height);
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
    drawing.setDocument(std::move(loaded->shapes), loaded->width, loaded->height);
    return true;
}
} // namespace litevector
