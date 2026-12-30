#pragma once
// Artboards: the pages of a document. They are rectangles in document units, in
// a list; artwork does not belong to one. Any change to the list is one command,
// so adding, deleting, moving, resizing and renaming are each one undo step.

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "core/document/document.hpp"
#include "core/document/drawing_types.hpp"
#include "core/document/history.hpp"
#include "core/geometry/bounds.hpp"

inline constexpr std::size_t kMaxArtboards = 1024; // what the file reader accepts
inline constexpr int kMaxArtboardPos = 10'000'000;

inline Bounds artboardBounds(const Artboard& a)
{
    return Bounds{static_cast<double>(a.x), static_cast<double>(a.y), static_cast<double>(a.x) + a.width,
                  static_cast<double>(a.y) + a.height};
}

// The rectangle around all artboards: what the view scrolls over.
inline Bounds artboardArea(const Document& doc)
{
    Bounds area{};
    for (std::size_t i = 0; i < doc.artboards.size(); ++i)
    {
        const Bounds b = artboardBounds(doc.artboards[i]);
        area = i == 0 ? b
                      : Bounds{std::min(area.x0, b.x0), std::min(area.y0, b.y0), std::max(area.x1, b.x1),
                               std::max(area.y1, b.y1)};
    }
    return area;
}

// `wanted` held inside the list (an undo may have taken that artboard away).
inline std::size_t artboardIndex(const Document& doc, std::size_t wanted)
{
    return doc.artboards.empty() ? 0 : std::min(wanted, doc.artboards.size() - 1);
}

// The artboard under `p`: `preferred` when it is one of them, else the last in the list.
inline std::optional<std::size_t> artboardAt(const Document& doc, Point p, std::size_t preferred)
{
    const auto inside = [&](std::size_t i)
    {
        const Bounds b = artboardBounds(doc.artboards[i]);
        return p.x >= b.x0 && p.x <= b.x1 && p.y >= b.y0 && p.y <= b.y1;
    };
    if (preferred < doc.artboards.size() && inside(preferred))
        return preferred;
    for (std::size_t i = doc.artboards.size(); i-- > 0;)
        if (inside(i))
            return i;
    return std::nullopt;
}

// "Artboard N" with the first N not taken.
inline std::string nextArtboardName(const std::vector<Artboard>& list)
{
    for (std::size_t n = 1;; ++n)
    {
        const std::string name = "Artboard " + std::to_string(n);
        if (std::none_of(list.begin(), list.end(), [&](const Artboard& a) { return a.name == name; }))
            return name;
    }
}

// A new artboard the size of `like`, to the right of everything.
inline Artboard artboardBeside(const Document& doc, const Artboard& like)
{
    constexpr int kGap = 40;
    const int right = static_cast<int>(artboardArea(doc).x1);
    return Artboard{nextArtboardName(doc.artboards), std::min(right + kGap, kMaxArtboardPos), like.y, like.width,
                    like.height};
}

// A name the file format takes: no control characters, not too long, not empty.
inline bool validArtboardName(std::string_view name)
{
    return !name.empty() && name.size() <= kMaxNameBytes &&
           std::none_of(name.begin(), name.end(),
                        [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; });
}

class SetArtboardsCommand final : public Command
{
public:
    SetArtboardsCommand(std::vector<Artboard> before, std::vector<Artboard> after)
        : before_(std::move(before)), after_(std::move(after))
    {
    }
    void apply(Document& doc) override { doc.artboards = after_; }
    void revert(Document& doc) override { doc.artboards = before_; }

private:
    std::vector<Artboard> before_, after_;
};

// The command that makes `list` the artboards, with sizes and places held to the
// limits. Nothing when that changes nothing or the list is empty or too long.
inline std::unique_ptr<Command> setArtboardsCommand(const Document& doc, std::vector<Artboard> list)
{
    if (list.empty() || list.size() > kMaxArtboards)
        return nullptr;
    for (Artboard& a : list)
    {
        a.width = std::clamp(a.width, kMinPageSize, kMaxPageSize);
        a.height = std::clamp(a.height, kMinPageSize, kMaxPageSize);
        a.x = std::clamp(a.x, -kMaxArtboardPos, kMaxArtboardPos);
        a.y = std::clamp(a.y, -kMaxArtboardPos, kMaxArtboardPos);
    }
    if (list == doc.artboards)
        return nullptr;
    return std::make_unique<SetArtboardsCommand>(doc.artboards, std::move(list));
}
