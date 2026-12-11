#pragma once
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>
#include "core/document/history.hpp"

// The edits a Drawing can make, one class each. Every one keeps what it needs to
// undo itself and leaves the page exactly as it was when reverted.

// Puts shapes on top of the page. Built with the shapes to add; apply() moves
// them onto the page and revert() takes them back off. Reverting relies on undo
// being a stack: the shapes are the last ones on the page again by then.
class AddShapesCommand final : public Command
{
public:
    explicit AddShapesCommand(std::vector<Shape> shapes) : held_(std::move(shapes)), count_(held_.size()) {}

    void apply(Page& page) override
    {
        for (Shape& s : held_)
            page.shapes.push_back(std::move(s));
        held_.clear();
    }
    void revert(Page& page) override
    {
        const auto first = page.shapes.end() - static_cast<std::ptrdiff_t>(count_);
        held_.assign(std::make_move_iterator(first), std::make_move_iterator(page.shapes.end()));
        page.shapes.erase(first, page.shapes.end());
    }

private:
    std::vector<Shape> held_; // the shapes while the command is not applied
    std::size_t count_;
};

// Takes shapes off the page by id, remembering where each was so that reverting
// puts every one back in its place.
class RemoveShapesCommand final : public Command
{
public:
    explicit RemoveShapesCommand(std::vector<ShapeId> ids) : ids_(ids.begin(), ids.end()) {}

    void apply(Page& page) override
    {
        removed_.clear();
        std::vector<Shape> kept;
        kept.reserve(page.shapes.size());
        for (std::size_t i = 0; i < page.shapes.size(); ++i)
        {
            if (ids_.contains(page.shapes[i].id))
                removed_.emplace_back(i, std::move(page.shapes[i]));
            else
                kept.push_back(std::move(page.shapes[i]));
        }
        page.shapes = std::move(kept);
    }
    void revert(Page& page) override
    {
        std::vector<Shape> all;
        all.reserve(page.shapes.size() + removed_.size());
        std::size_t next = 0, kept = 0;
        const std::size_t total = page.shapes.size() + removed_.size();
        for (std::size_t i = 0; i < total; ++i)
        {
            if (next < removed_.size() && removed_[next].first == i)
                all.push_back(std::move(removed_[next++].second));
            else
                all.push_back(std::move(page.shapes[kept++]));
        }
        page.shapes = std::move(all);
        removed_.clear();
    }

private:
    std::set<ShapeId> ids_;
    std::vector<std::pair<std::size_t, Shape>> removed_; // (index, shape), ascending
};

// Replaces shapes (same ids) by their changed versions: a move, a resize, a
// style change, an anchor drag. Holds both versions of each, so it works for
// any change a tool can make to a shape.
class ModifyShapesCommand final : public Command
{
public:
    struct Change
    {
        Shape before, after;
    };
    explicit ModifyShapesCommand(std::vector<Change> changes) : changes_(std::move(changes)) {}

    void apply(Page& page) override { set(page, true); }
    void revert(Page& page) override { set(page, false); }

private:
    void set(Page& page, bool after)
    {
        std::unordered_map<ShapeId, std::size_t> at;
        at.reserve(page.shapes.size());
        for (std::size_t i = 0; i < page.shapes.size(); ++i)
            at[page.shapes[i].id] = i;
        for (const Change& c : changes_)
            if (const auto it = at.find(c.before.id); it != at.end())
                page.shapes[it->second] = after ? c.after : c.before;
    }
    std::vector<Change> changes_;
};

// Changes the drawing order. Holds the whole order before and after, by id.
class ReorderCommand final : public Command
{
public:
    ReorderCommand(std::vector<ShapeId> before, std::vector<ShapeId> after)
        : before_(std::move(before)), after_(std::move(after))
    {
    }

    void apply(Page& page) override { arrange(page, after_); }
    void revert(Page& page) override { arrange(page, before_); }

private:
    static void arrange(Page& page, const std::vector<ShapeId>& order)
    {
        std::unordered_map<ShapeId, std::size_t> rank;
        rank.reserve(order.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            rank[order[i]] = i;
        std::stable_sort(page.shapes.begin(), page.shapes.end(),
                         [&](const Shape& a, const Shape& b) { return rank.at(a.id) < rank.at(b.id); });
    }
    std::vector<ShapeId> before_, after_;
};

// Changes the page size. The shapes are untouched, so reverting only needs the
// old size.
class ResizeCommand final : public Command
{
public:
    ResizeCommand(int oldW, int oldH, int newW, int newH) : oldW_(oldW), oldH_(oldH), newW_(newW), newH_(newH) {}

    void apply(Page& page) override
    {
        page.width = newW_;
        page.height = newH_;
    }
    void revert(Page& page) override
    {
        page.width = oldW_;
        page.height = oldH_;
    }

private:
    int oldW_, oldH_, newW_, newH_;
};
