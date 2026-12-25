#pragma once
#include <cstdint>

// The id of a node of the document tree (a layer, a group or a shape). Unique in
// a document, never reused while it is open, and unchanged when the node moves, so
// selections and history can name it. 0 means none.
using NodeId = std::uint32_t;
