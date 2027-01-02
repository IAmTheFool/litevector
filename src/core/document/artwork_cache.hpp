#pragma once
// What the artwork layer of the canvas paints: a copy of each paint step with its
// box, so that after an edit only the changed area is painted again, and only the
// shapes that reach into the area being painted are drawn.

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>
#include "core/document/clip.hpp"

// A box around everything the shape paints, stroke included. Generous on purpose:
// too large only costs time, too small leaves traces on the canvas.
inline std::optional<Bounds> paintBounds(const Shape& s)
{
    const DrawnPaths drawn = drawnPaths(s);
    auto box = pathsBounds(drawn.get());
    if (box && s.style.stroke)
    {
        const float reach = s.style.join == StrokeJoin::Miter ? std::max(s.style.miterLimit, 1.5f) : 1.5f;
        const float sides = s.style.align == StrokeAlign::Center ? 0.5f : 1.0f;
        const double line = static_cast<double>(s.style.strokeWidth * sides * reach) * width::widest(s.style.widths);
        box = box->expanded(std::max(line, strokeReach(s))); // strokeReach: the arrowheads
    }
    return box;
}

// The box around everything visible that is painted; empty for none.
inline std::optional<Bounds> artworkBounds(const Document& doc)
{
    std::optional<Bounds> all;
    for (const PaintStep& step : paintSteps(doc))
        if (step.kind == PaintStep::Kind::Shape)
            all = unitedBounds(all, paintBounds(*step.shape));
    return all;
}

class ArtworkCache
{
public:
    struct Item
    {
        PaintStep::Kind kind = PaintStep::Kind::Shape;
        std::optional<Shape> shape; // of a Shape or ClipBegin step
        float opacity = 1.0f;
        BlendMode blend = BlendMode::Normal;
        std::optional<Bounds> box; // the shape's; for a LayerBegin or ClipBegin, of all inside
        std::size_t end = 0;       // for a LayerBegin or ClipBegin: its closing step
        bool dimmed = false;       // see PaintStep
    };
    // What an update changed: everything, the area, or (neither) nothing.
    struct Damage
    {
        bool full = false;
        std::optional<Bounds> area; // document units
    };

    const std::vector<Item>& items() const { return items_; }

    Damage update(const Document& doc)
    {
        const std::vector<PaintStep> steps = paintSteps(doc);
        if (!sameStructure(steps) || artboards_ != doc.artboards)
        {
            rebuild(steps);
            artboards_ = doc.artboards;
            return {true, std::nullopt};
        }
        Damage damage;
        bool changed = false;
        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            Item& item = items_[i];
            const Shape* now = steps[i].shape;
            if (!now || !item.shape || *now == *item.shape)
                continue;
            const auto box = paintBounds(*now);
            // A mask's own box is not kept (item.box is its contents'), so ask again.
            damage.area = unitedBounds(damage.area, unitedBounds(paintBounds(*item.shape), box));
            item.shape = *now;
            if (item.kind == PaintStep::Kind::Shape)
                item.box = box;
            changed = true;
        }
        if (changed)
            close();
        return damage;
    }

private:
    bool sameStructure(const std::vector<PaintStep>& steps) const
    {
        return std::equal(steps.begin(), steps.end(), items_.begin(), items_.end(),
                          [](const PaintStep& a, const Item& b)
                          {
                              return a.kind == b.kind && a.opacity == b.opacity && a.blend == b.blend && a.dimmed == b.dimmed &&
                                     (a.shape != nullptr) == b.shape.has_value() &&
                                     (!a.shape || a.shape->id == b.shape->id);
                          });
    }

    void rebuild(const std::vector<PaintStep>& steps)
    {
        items_.clear();
        items_.reserve(steps.size());
        for (const PaintStep& step : steps)
        {
            Item item{step.kind, std::nullopt, step.opacity, step.blend, std::nullopt, 0, step.dimmed};
            if (step.shape)
                item.shape = *step.shape;
            if (step.kind == PaintStep::Kind::Shape)
                item.box = paintBounds(*step.shape);
            items_.push_back(std::move(item));
        }
        close();
    }

    // Gives every LayerBegin and ClipBegin its end and the box of what is inside.
    void close()
    {
        std::vector<std::size_t> open;
        const auto grow = [&](const std::optional<Bounds>& box)
        {
            if (!open.empty())
                items_[open.back()].box = unitedBounds(items_[open.back()].box, box);
        };
        for (std::size_t i = 0; i < items_.size(); ++i)
            switch (items_[i].kind)
            {
            case PaintStep::Kind::Shape: grow(items_[i].box); break;
            case PaintStep::Kind::LayerBegin:
            case PaintStep::Kind::ClipBegin:
                items_[i].box.reset();
                open.push_back(i);
                break;
            case PaintStep::Kind::LayerEnd:
            case PaintStep::Kind::ClipEnd:
            {
                const std::size_t begin = open.back();
                open.pop_back();
                items_[begin].end = i;
                grow(items_[begin].box);
                break;
            }
            }
    }

    std::vector<Item> items_;
    std::vector<Artboard> artboards_;
};
