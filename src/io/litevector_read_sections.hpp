#pragma once
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>
#include "core/document/guide.hpp"
#include "core/document/swatches.hpp"
#include "io/litevector_read_shape.hpp"
#include "io/text_numbers.hpp"

// The optional sections after the last layer of a .litevector file.
namespace litevector
{
namespace detail
{
// The guides after their word "G": the count, then each one.
inline bool readGuides(textnum::TokenReader& t, std::vector<Guide>& guides)
{
    std::size_t count = 0;
    if (!t.readSize(count) || count < 1 || count > kMaxGuides)
        return false;
    std::string_view word;
    for (std::size_t i = 0; i < count; ++i)
    {
        Guide g;
        if (!t.next(word) || (word != "V" && word != "H"))
            return false;
        g.vertical = word == "V"; // before the next read: `word` points into the reader's buffer
        if (!t.readReal(g.pos) || !guideSane(g))
            return false;
        guides.push_back(g);
    }
    return true;
}

// The swatches after their word "W": the count, then each paint.
inline bool readSwatches(textnum::TokenReader& t, std::vector<Paint>& swatches)
{
    std::size_t count = 0;
    if (!t.readSize(count) || count < 1 || count > kMaxSwatches)
        return false;
    for (std::size_t i = 0; i < count; ++i)
    {
        std::optional<Paint> p;
        if (!readPaint(t, p) || !p)
            return false;
        swatches.push_back(std::move(*p));
    }
    return swatchesSane(swatches);
}

// The optional sections after the last layer (see writeDocument): the guides,
// then the swatches, each at most once.
inline bool readSections(textnum::TokenReader& t, std::vector<Guide>& guides, std::vector<Paint>& swatches)
{
    std::string_view word;
    if (t.atEnd())
        return true;
    if (!t.next(word))
        return false;
    if (word == "G")
    {
        if (!readGuides(t, guides))
            return false;
        if (t.atEnd())
            return true;
        if (!t.next(word))
            return false;
    }
    return word == "W" && readSwatches(t, swatches);
}
} // namespace detail
} // namespace litevector
