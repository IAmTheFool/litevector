#pragma once
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include "core/ops/repeat_transform.hpp"
#include "core/text/number_input.hpp"
#include "state/app_state.hpp"

// Transform Again, and the Move, Rotate, Scale, Reflect, Shear and Transform Each
// dialogs. A dialog is up to five numbers (`Fields`), read back by confirm().
namespace xformcmd
{
using Command = UiState::TransformCommand;

inline constexpr std::size_t kFields = 5;

struct Fields
{
    std::array<std::string, kFields> label, text; // an empty label: no such field
};

inline const char* title(Command c)
{
    constexpr const char* kTitles[] = {"Move", "Rotate", "Scale", "Reflect", "Shear", "Transform Each"};
    return kTitles[static_cast<std::size_t>(c)];
}

inline bool hasTarget(const AppState& s) { return selops::selectionBounds(s.drawing, s.selection).has_value(); }

// Does `r` now and remembers it. False, with a message where one helps, when the
// drawing did not change.
inline bool run(AppState& s, const xform::Repeat& r)
{
    s.finishTool();
    const NodeId parent = s.scope.insertParent(s.drawing.document());
    if (r.copy && parent == 0)
    {
        s.notice.set("The active layer is hidden or locked");
        return false;
    }
    const xform::Outcome outcome = xform::perform(s.drawing, s.selection, r, parent, s.scaleStrokes);
    if (outcome == xform::Outcome::TooFar)
        s.notice.set("That would take the art too far from the page");
    if (outcome != xform::Outcome::Done)
        return false;
    s.selection.clearAnchors();
    s.lastTransform = r;
    return true;
}

// Object > Transform Again.
inline void again(AppState& s)
{
    if (!hasTarget(s))
        return;
    if (!s.lastTransform)
    {
        s.notice.set("Nothing to repeat yet: move, rotate or scale something first");
        return;
    }
    const xform::Repeat last = *s.lastTransform; // run() assigns lastTransform
    run(s, last);
}

inline void open(AppState& s, Command command)
{
    s.finishTool();
    if (!hasTarget(s))
        return;
    s.transformCommand = command;
    s.releaseFocus();
    s.openOverlay(Overlay::TransformDialog);
}

// What the dialog starts with: the last values, and for the center the reference
// point chosen in the Transform panel.
inline Fields fields(const AppState& s)
{
    Fields f;
    const auto& v = s.transformValues;
    const std::string unit = units::name(s.units);
    const auto length = [&s](double d) { return units::format(d, s.units); };
    const auto number = [](double d) { return xform::formatNumber(d); };
    const auto set = [&f](std::size_t i, std::string label, std::string text)
    {
        f.label[i] = std::move(label);
        f.text[i] = std::move(text);
    };
    const auto center = [&](std::size_t i)
    {
        const auto box = selops::selectionBounds(s.drawing, s.selection, s.previewBounds);
        const Point p = box ? xform::refPoint(*box, s.transformRef) : Point{};
        set(i, "Center X (" + unit + ")", length(p.x));
        set(i + 1, "Center Y (" + unit + ")", length(p.y));
    };
    switch (s.transformCommand)
    {
    case Command::Move:
        set(0, "Right (" + unit + ")", length(v.moveX));
        set(1, "Down (" + unit + ")", length(v.moveY));
        break;
    case Command::Rotate:
        set(0, "Angle (degrees, clockwise)", number(v.rotate));
        center(1);
        break;
    case Command::Scale:
        set(0, "Horizontal %", number(v.scaleX));
        set(1, "Vertical %", number(v.scaleY));
        center(2);
        break;
    case Command::Reflect:
        set(0, "Axis angle (0 flat, 90 upright)", number(v.reflectAxis));
        center(1);
        break;
    case Command::Shear:
        set(0, "Shear angle (-85 to 85)", number(v.shear));
        set(1, "Axis angle (0 flat, 90 upright)", number(v.shearAxis));
        center(2);
        break;
    case Command::Each:
        set(0, "Horizontal %", number(v.each.scaleX * 100));
        set(1, "Vertical %", number(v.each.scaleY * 100));
        set(2, "Move right (" + unit + ")", length(v.each.moveX));
        set(3, "Move down (" + unit + ")", length(v.each.moveY));
        set(4, "Angle (degrees, clockwise)", number(v.each.angle));
        break;
    }
    return f;
}

// OK and Copy. `typed` is the text of the fields; `reflectX` and `reflectY` are for
// Transform Each. False, and the dialog stays, when a number cannot be used.
inline bool confirm(AppState& s, const std::array<std::string, kFields>& typed, bool copy, bool reflectX = false,
                    bool reflectY = false)
{
    const Fields start = fields(s);
    std::array<double, kFields> n{};
    for (std::size_t i = 0; i < kFields; ++i)
    {
        if (start.label[i].empty())
            continue;
        const bool length = start.label[i].ends_with("(" + std::string(units::name(s.units)) + ")");
        std::optional<double> v = numinput::evaluate(typed[i], length ? units::name(s.units) : "");
        if (v && length)
            *v *= units::factor(s.units);
        if (!v || !std::isfinite(*v) || std::fabs(*v) > xform::kFarthest)
        {
            s.notice.set("Enter a number for " + start.label[i]);
            return false;
        }
        n[i] = *v;
    }

    // The center as the field shows it is the exact point, not its rounded text.
    const auto box = selops::selectionBounds(s.drawing, s.selection, s.previewBounds);
    const auto center = [&](std::size_t i)
    {
        Point p{n[i], n[i + 1]};
        if (box)
        {
            const Point exact = xform::refPoint(*box, s.transformRef);
            if (typed[i] == start.text[i])
                p.x = exact.x;
            if (typed[i + 1] == start.text[i + 1])
                p.y = exact.y;
        }
        return p;
    };
    const auto badScale = [](double percent) { return std::fabs(percent) < 0.01 || std::fabs(percent) > 100000; };
    const auto refuse = [&s](const char* why)
    {
        s.notice.set(why);
        return false;
    };
    constexpr const char* kScaleRange = "A scale is from 0.01 to 100000 percent, not 0";

    auto& v = s.transformValues;
    xform::Repeat r{Affine{}, copy};
    switch (s.transformCommand)
    {
    case Command::Move:
        v.moveX = n[0];
        v.moveY = n[1];
        r.what = Affine::translation({n[0], n[1]});
        break;
    case Command::Rotate:
        v.rotate = n[0];
        r.what = Affine::rotation(center(1), xform::radians(n[0]));
        break;
    case Command::Scale:
        if (badScale(n[0]) || badScale(n[1]))
            return refuse(kScaleRange);
        v.scaleX = n[0];
        v.scaleY = n[1];
        r.what = Affine::scaling(center(2), n[0] / 100, n[1] / 100);
        break;
    case Command::Reflect:
        v.reflectAxis = n[0];
        r.what = xform::reflection(center(1), n[0]);
        break;
    case Command::Shear:
        if (std::fabs(n[0]) > 85)
            return refuse("A shear angle is from -85 to 85 degrees");
        v.shear = n[0];
        v.shearAxis = n[1];
        r.what = xform::shearing(center(2), n[0], n[1]);
        break;
    case Command::Each:
        if (badScale(n[0]) || badScale(n[1]))
            return refuse(kScaleRange);
        v.each = {n[0] / 100, n[1] / 100, n[2], n[3], n[4], reflectX, reflectY, s.transformRef};
        r.what = v.each;
        break;
    }
    s.closeOverlay(Overlay::TransformDialog);
    run(s, r);
    return true;
}
} // namespace xformcmd
