#pragma once
#include <optional>
#include "core/geometry/bounds.hpp"

// The arithmetic behind the scrollbars and the page's place in the view, with no
// state: give it sizes, get sizes back. The Viewport (viewport.hpp) keeps the
// zoom and the scroll and asks for these. Pure, no liteui, unit-tested alone.

// The page is shown inside a margin, and a scrollbar is this thick.
inline constexpr double kViewMargin = 24.0;
inline constexpr double kScrollbarSize = 12.0; // keep equal to liteui's kScrollbarThickness
inline constexpr double kMinThumbLen = 24.0;

// Sizes derived from the viewport: where the page sits and how far it scrolls.
struct ViewGeometry
{
    double cw = 0, ch = 0; // zoomed content size (page + margins)
    bool vbar = false, hbar = false;
    double availW = 0, availH = 0; // view minus the scrollbars showing
    double offX = 0, offY = 0;     // centering offset on an axis that fits
    double minX = 0, minY = 0;     // smallest scroll offset: below 0 when artwork lies left or above
    double maxX = 0, maxY = 0;     // largest scroll offset
};

// What must be reachable besides the page.
struct ScrollReach
{
    // The artwork, in zoomed logical units from the top left of the scrolled area.
    std::optional<Bounds> art;
    // Where the view is scrolled to: it stays inside the range.
    double scrollX = 0, scrollY = 0;
};

struct Thumb
{
    double pos = 0, len = 0;
};

// The geometry of a docW x docH page shown at `pxScale` logical units per
// document unit in a view of viewW x viewH logical units. Whether a scrollbar
// shows is worked out here, and a bar takes space from the other axis. A bar
// that only `reach` calls for does not move the centering, so that one that
// appears while a shape is dragged off the page does not shift the page.
ViewGeometry computeViewGeometry(double docW, double docH, double pxScale, double viewW, double viewH,
                                 const ScrollReach& reach = {});

// A scrollbar thumb on a track of length `track`, for content of length
// `content` scrolled by `scroll` (0..maxScroll). Never shorter than kMinThumbLen
// (nor longer than the track); on a track shorter than kMinThumbLen the thumb
// fills the track.
Thumb scrollbarThumb(double track, double content, double scroll, double maxScroll);