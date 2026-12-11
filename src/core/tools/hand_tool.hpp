#pragma once
#include "core/tools/tool.hpp"

// Moves the view. The canvas does the panning itself (view changes are not
// document changes), so this tool never receives events.
class HandTool final : public Tool
{
public:
    void pointerDown(ToolContext&, Point, const PointerInfo&) override {}
    void pointerMove(ToolContext&, Point, const PointerInfo&) override {}
    void pointerUp(ToolContext&, Point, const PointerInfo&) override {}
    void cancel(ToolContext&) override {}
    bool pansView() const override { return true; }
};
