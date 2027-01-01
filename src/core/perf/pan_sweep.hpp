#pragma once
// The pan that is timed (docs/performance.md): the view zoomed in past the fitted
// size and scrolled a step every frame, back and forth. The zoom is relative to
// the fit, so there is something to scroll at any window size and display scale.

#include <algorithm>
#include "core/viewport/zoom_view.hpp"

namespace perf
{
class PanSweep
{
public:
    static constexpr double kStepX = 16, kStepY = 9; // logical units per frame

    // `percentOfFit` above 100. Call once per frame; nothing until the view has a size.
    void step(ZoomView& view, double percentOfFit)
    {
        const double roomW = view.viewW() - 2.0 * kViewMargin, roomH = view.viewH() - 2.0 * kViewMargin;
        if (roomW <= 0 || roomH <= 0)
            return;
        const double fit = std::min(roomW * view.dpr() / view.docW(), roomH * view.dpr() / view.docH());
        const double zoom = std::clamp(fit * percentOfFit / 100.0, kMinZoom, kMaxZoom);
        if (view.zoom() != zoom) // the first frame, or a file was opened and fitted
            view.zoomAboutCenter(zoom);
        const ViewGeometry g = view.geometry();
        const double x = advance(view.scrollX(), dx_, g.maxX);
        view.scrollTo(x, advance(view.scrollY(), dy_, g.maxY));
    }

private:
    // One step from `at`, turning round at both ends.
    static double advance(double at, double& step, double max)
    {
        const double next = at + step;
        if (next <= 0 || next >= max)
            step = -step;
        return std::clamp(next, 0.0, max);
    }

    double dx_ = kStepX, dy_ = kStepY;
};
} // namespace perf
