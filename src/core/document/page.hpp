#pragma once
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
