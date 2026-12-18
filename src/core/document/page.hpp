#pragma once
#include <algorithm>
#include <vector>
#include "core/document/shape.hpp"

// The part of a document that edits change: the shapes, bottom first, and the
// page (artboard) size in document units.
struct Page
{
    std::vector<Shape> shapes;
    int width = 0;
    int height = 0;
};

// The shape with this id, or null.
inline Shape* findShape(Page& page, ShapeId id)
{
    const auto it = std::find_if(page.shapes.begin(), page.shapes.end(), [id](const Shape& s) { return s.id == id; });
    return it == page.shapes.end() ? nullptr : &*it;
}
inline const Shape* findShape(const Page& page, ShapeId id)
{
    return findShape(const_cast<Page&>(page), id);
}
