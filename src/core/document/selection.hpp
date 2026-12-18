#pragma once
#include <algorithm>
#include <compare>
#include <cstddef>
#include <set>
#include <utility>
#include <vector>
#include "core/document/page.hpp"

// One anchor of one path of one shape.
struct AnchorRef
{
    ShapeId shape = 0;
    std::size_t subpath = 0;
    std::size_t index = 0;
    friend constexpr auto operator<=>(const AnchorRef&, const AnchorRef&) = default;
};

// What is selected: whole shapes, and, for the Direct Selection tool, single
// anchors of them. Held by shape id, so it stays right when shapes are
// reordered; after an edit that can remove shapes or anchors (undo, delete),
// prune() drops what is gone. The selection is not part of the undo history.
//
// revision() changes on every real change, so the view can repaint by comparing.
class Selection
{
public:
    unsigned revision() const { return revision_; }
    bool empty() const { return shapes_.empty(); }
    std::size_t count() const { return shapes_.size(); }
    bool has(ShapeId id) const { return shapes_.contains(id); }
    const std::set<ShapeId>& shapes() const { return shapes_; }
    std::vector<ShapeId> ids() const { return {shapes_.begin(), shapes_.end()}; }

    void clear()
    {
        if (shapes_.empty() && anchors_.empty())
            return;
        shapes_.clear();
        anchors_.clear();
        ++revision_;
    }
    void only(ShapeId id) { set({id}); }
    void set(const std::vector<ShapeId>& ids)
    {
        std::set<ShapeId> next(ids.begin(), ids.end());
        if (next == shapes_ && anchors_.empty())
            return;
        shapes_ = std::move(next);
        anchors_.clear();
        ++revision_;
    }
    void add(ShapeId id)
    {
        if (shapes_.insert(id).second)
            ++revision_;
    }
    void remove(ShapeId id)
    {
        if (shapes_.erase(id) == 0)
            return;
        std::erase_if(anchors_, [id](const AnchorRef& a) { return a.shape == id; });
        ++revision_;
    }
    void toggle(ShapeId id)
    {
        if (has(id))
            remove(id);
        else
            add(id);
    }

    // ---- anchors ----
    const std::set<AnchorRef>& anchors() const { return anchors_; }
    bool hasAnchor(AnchorRef a) const { return anchors_.contains(a); }
    void clearAnchors()
    {
        if (anchors_.empty())
            return;
        anchors_.clear();
        ++revision_;
    }
    // Selecting an anchor selects its shape too.
    void addAnchor(AnchorRef a)
    {
        const bool shapeNew = shapes_.insert(a.shape).second;
        if (anchors_.insert(a).second || shapeNew)
            ++revision_;
    }
    void toggleAnchor(AnchorRef a)
    {
        if (hasAnchor(a))
        {
            anchors_.erase(a);
            ++revision_;
        }
        else
            addAnchor(a);
    }
    void onlyAnchor(AnchorRef a)
    {
        anchors_.clear();
        addAnchor(a);
        ++revision_;
    }

    // Drops every shape that is no longer on the page and every anchor that is
    // no longer on its path.
    void prune(const Page& page)
    {
        std::set<ShapeId> kept;
        for (const Shape& s : page.shapes)
            if (shapes_.contains(s.id))
                kept.insert(s.id);
        bool changed = kept != shapes_;
        shapes_ = std::move(kept);
        for (auto it = anchors_.begin(); it != anchors_.end();)
        {
            const auto shape = std::find_if(page.shapes.begin(), page.shapes.end(),
                                            [&](const Shape& s) { return s.id == it->shape; });
            if (shape == page.shapes.end() || it->subpath >= shape->subpaths.size() ||
                it->index >= shape->subpaths[it->subpath].anchors.size())
            {
                it = anchors_.erase(it);
                changed = true;
            }
            else
                ++it;
        }
        if (changed)
            ++revision_;
    }

private:
    std::set<ShapeId> shapes_;
    std::set<AnchorRef> anchors_;
    unsigned revision_ = 0;
};
