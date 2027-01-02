#pragma once
#include "io/litevector_style_words.hpp"
#include "io/litevector_write_group.hpp"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#include "io/litevector_write_selections.hpp"
#include "core/document/document_check.hpp"
#include "core/document/drawing.hpp"
#include "io/litevector_text.hpp"
#include "io/litevector_live.hpp"
#include "io/text_numbers.hpp"

// The .litevector file: the artboards and the tree of layers, groups and shapes as
// plain whitespace-separated text, parents before their children, bottom first:
//   LITEVECTOR1
//   <artboardCount>
//   <x> <y> <width> <height> <name>              (one line per artboard)
//   <layerCount>
//   then each layer, and everything in it, as nodes:
//   L <visible> <locked> <name> <childCount>     a layer, then its children (sublayers too)
//   Y <visible> <locked> <name> <r> <g> <b> <print> <template> <dim> <childCount>
//                                                a layer whose options differ from the defaults
//   G <visible> <locked> <name> <childCount>     a group, then its children
//   S <visible> <locked> <name> <fillRule> <fill paint> <stroke paint>   (M: a clipping mask)
//   H <visible> <locked> <name> <opacity> <childCount>    (a see-through G)
//   B <mode> before an S, M, G or H line: its blend mode, 1 to 11 (BlendMode)
//   A ... before an S or M line (after B): its arrowheads (litevector_style_words.hpp)
//   W ... before an S or M line (after A): its width profile
//     <strokeWidth> <cap> <join> <miterLimit> <align> <fitDashes> <dashOffset>
//     <dash> <gap> <dash2> <gap2> <dash3> <gap3> <opacity> <pathCount>   a shape
//   <closed> <anchorCount>                       one line per path of a shape,
//   <x> <y> <inX> <inY> <outX> <outY> <flags>    then one per anchor; flags 2 and 3
//     are followed by <radius> <cornerType> (a live corner)
// and after the last layer, each left out when empty, the guides (G) and the
// swatches (W), then the saved selections (N). A saved selection names nodes by
// their place in the file: the first layer is 2, and each node after it (parents
// before children) is one more. These are the ids the nodes get when read.
// A name is written as "<length in bytes> <the bytes>". Coordinates are in document
// units, the handles are offsets from their anchor. Numbers are written in the
// shortest form that reads back as exactly the same number, the same way on every
// machine (see io/text_numbers.hpp). The format is documented in
// docs/file-format.md. Depends on core/ only.
namespace litevector
{
// The version written, and the oldest still read. A file says which one it is in
// its first word, "LITEVECTOR" and the number.
inline constexpr int kOldestVersion = 1;
inline constexpr int kCurrentVersion = 1;

namespace detail
{
inline constexpr std::string_view kMagicPrefix = "LITEVECTOR";

// The version a magic word names, or 0 when it is not one: "LITEVECTOR" and the
// number written plainly (no sign, no leading zero, no other text).
//
// A released version never changes. When the layout changes, raise
// kCurrentVersion, add a table of what each version has (a version-to-features
// function, so reading code asks "does this version have X?") and keep reading every older one; never test "is
// this the current version".
inline int versionOf(std::string_view magic)
{
    if (magic.size() <= kMagicPrefix.size() || magic.substr(0, kMagicPrefix.size()) != kMagicPrefix)
        return 0;
    const std::string_view digits = magic.substr(kMagicPrefix.size());
    if (digits.size() > 4 || digits[0] == '0')
        return 0;
    int version = 0;
    for (char c : digits)
    {
        if (c < '0' || c > '9')
            return 0;
        version = version * 10 + (c - '0');
    }
    return version;
}

// A paint: 0 (none) or 1 (a color) and four channels, or 2 (linear) or 3 (radial)
// with the start, the end, the number of stops and each stop's offset and color.
inline void putChannels(std::ostream& out, const Rgba8& v)
{
    for (const int channel : {v.r, v.g, v.b, v.a})
    {
        out.put(' ');
        textnum::putInt(out, channel);
    }
}
inline void putPaint(std::ostream& out, const std::optional<Paint>& p)
{
    const Gradient* g = p ? p->gradient() : nullptr;
    if (!g)
    {
        textnum::putInt(out, p ? 1 : 0);
        putChannels(out, p ? *p->solid() : Rgba8{0, 0, 0, 255});
        return;
    }
    textnum::putInt(out, 2 + static_cast<int>(g->kind));
    for (const double v : {g->start.x, g->start.y, g->end.x, g->end.y})
    {
        out.put(' ');
        textnum::putReal(out, v);
    }
    out.put(' ');
    textnum::putSize(out, g->stops.size());
    for (const GradientStop& s : g->stops)
    {
        out.put(' ');
        textnum::putReal(out, s.offset);
        putChannels(out, s.color);
    }
}

// A name: its length, a space and the bytes. The reader takes exactly that many.
inline void putName(std::ostream& out, const std::string& name)
{
    textnum::putSize(out, name.size());
    out.put(' ');
    out.write(name.data(), static_cast<std::streamsize>(name.size()));
}

inline void putShapeBody(std::ostream& out, const Shape& s)
{
    textnum::putInt(out, static_cast<int>(s.fillRule));
    out.put(' ');
    putPaint(out, s.style.fill);
    out.put(' ');
    putPaint(out, s.style.stroke);
    out.put(' ');
    textnum::putReal(out, s.style.strokeWidth);
    out.put(' ');
    textnum::putInt(out, static_cast<int>(s.style.cap));
    out.put(' ');
    textnum::putInt(out, static_cast<int>(s.style.join));
    out.put(' ');
    textnum::putReal(out, s.style.miterLimit);
    out.put(' ');
    textnum::putInt(out, static_cast<int>(s.style.align));
    out.put(' ');
    textnum::putInt(out, s.style.fitDashes ? 1 : 0);
    out.put(' ');
    for (const float v : {s.style.dashOffset, s.style.dash, s.style.gap, s.style.dash2, s.style.gap2, s.style.dash3,
                          s.style.gap3})
    {
        textnum::putReal(out, v);
        out.put(' ');
    }
    textnum::putReal(out, s.style.opacity);
    out.put(' ');
    textnum::putSize(out, s.subpaths.size());
    out.put(' ');
    putLive(out, s.live);
    out.put('\n');
    for (const Path& path : s.subpaths)
        putPath(out, path);
}

// A node and everything under it.
inline void putNode(std::ostream& out, const Document& doc, const Node& n)
{
    const Shape* shape = std::get_if<Shape>(&n.content);
    const Group* group = std::get_if<Group>(&n.content);
    const bool faded = group && group->opacity < 1.0f;
    const BlendMode blend = shape ? shape->style.blend : (group ? group->blend : BlendMode::Normal);
    if (n.info.op != BooleanOp::Unite) // O <operation>, in a compound
    {
        out.write("O ", 2);
        textnum::putInt(out, static_cast<int>(n.info.op));
        out.put(' ');
    }
    if (group && group->compound)
        out.write("C ", 2);
    putLivePaintWords(out, n, group, [&out](const std::optional<Paint>& p) { putPaint(out, p); });
    if (blend != BlendMode::Normal) // a word before the line: B <mode>
    {
        out.write("B ", 2);
        textnum::putInt(out, static_cast<int>(blend));
        out.put(' ');
    }
    if (shape)
    {
        putArrowWords(out, shape->style);
        putWidthWords(out, shape->style.widths);
    }
    if (const TextObject* text = shape ? textOf(*shape) : nullptr)
        detail::putText(out, *text);
    const Layer* layer = std::get_if<Layer>(&n.content);
    const bool options = layer && !(*layer == Layer{}); // Y: a layer whose options are not the defaults
    out.put(layer ? (options ? 'Y' : 'L') : (group ? (faded ? 'H' : 'G') : (shape && shape->clipping ? 'M' : 'S')));
    out.put(' ');
    textnum::putInt(out, n.info.visible ? 1 : 0);
    out.put(' ');
    textnum::putInt(out, n.info.locked ? 1 : 0);
    out.put(' ');
    putName(out, n.info.name);
    out.put(' ');
    if (const Shape* s = std::get_if<Shape>(&n.content))
    {
        putShapeBody(out, *s);
        return;
    }
    if (options)
    {
        for (const int v : {int{layer->color.r}, int{layer->color.g}, int{layer->color.b}, layer->printable ? 1 : 0,
                            layer->isTemplate ? 1 : 0, layer->dim ? 1 : 0})
        {
            textnum::putInt(out, v);
            out.put(' ');
        }
    }
    if (faded)
    {
        textnum::putReal(out, group->opacity);
        out.put(' ');
    }
    textnum::putSize(out, n.children.size());
    out.put('\n');
    for (NodeId c : n.children)
        if (const Node* child = findNode(doc, c))
            putNode(out, doc, *child);
}

// Writes the whole document: the one body behind every write().
inline void writeDocument(std::ostream& out, const Document& doc)
{
    out.write(kMagicPrefix.data(), static_cast<std::streamsize>(kMagicPrefix.size()));
    textnum::putInt(out, kCurrentVersion);
    out.put('\n');
    textnum::putSize(out, doc.artboards.size());
    out.put('\n');
    for (const Artboard& a : doc.artboards)
    {
        for (const int v : {a.x, a.y, a.width, a.height})
        {
            textnum::putInt(out, v);
            out.put(' ');
        }
        putName(out, a.name);
        out.put('\n');
    }
    const Node* root = findNode(doc, doc.root);
    textnum::putSize(out, root ? root->children.size() : 0);
    out.put('\n');
    if (root)
        for (NodeId layer : root->children)
            if (const Node* n = findNode(doc, layer))
                putNode(out, doc, *n);
    if (!doc.guides.empty()) // optional trailing section: G <count>, then V|H <position> per guide
    {
        out.write("G ", 2);
        textnum::putSize(out, doc.guides.size());
        out.put('\n');
        for (const Guide& g : doc.guides)
        {
            out.put(g.vertical ? 'V' : 'H');
            out.put(' ');
            textnum::putReal(out, g.pos);
            out.put('\n');
        }
    }
    if (!doc.swatches.empty()) // optional trailing section: W <count>, then a paint per swatch
    {
        out.write("W ", 2);
        textnum::putSize(out, doc.swatches.size());
        out.put('\n');
        for (const Paint& p : doc.swatches)
        {
            putPaint(out, p);
            out.put('\n');
        }
    }
    if (!doc.savedSelections.empty()) // optional trailing section, after the swatches
        putSavedSelections(out, doc, putName);
}
} // namespace detail

// A drawing, or a snapshot of one (what a worker thread writes, see
// Drawing::snapshot): the same bytes either way.
inline void write(std::ostream& out, const Drawing& drawing)
{
    detail::writeDocument(out, drawing.document());
}
inline void write(std::ostream& out, const DrawingSnapshot& snapshot)
{
    detail::writeDocument(out, snapshot.document);
}
} // namespace litevector
