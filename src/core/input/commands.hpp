// Every command that can have a shortcut: its stable name (what the preferences
// file and the menus use), its title and its default key. To add a command, add
// a row here and give its menu item the same name. Pure logic, no liteui.
#pragma once
#include <cctype>
#include <string>
#include <string_view>
#include <vector>
#include "core/document/shape.hpp"
#include "core/tools/tool_registry.hpp"
#include "core/workspace/panel_registry.hpp"

namespace commands
{
struct Command
{
    std::string id;
    std::string category;
    std::string title;
    std::string key; // the default chord as text, "" for none
};

// "Paste in Place..." -> "paste_in_place"
inline std::string slug(std::string_view name)
{
    std::string out;
    for (const char c : name)
        if (std::isalnum(static_cast<unsigned char>(c)))
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        else if (c == ' ' && !out.empty())
            out += '_';
    return out;
}

inline std::string toolCommand(ToolId id) { return "tool." + slug(toolName(id)); }

namespace detail
{
inline std::vector<Command> build()
{
    std::vector<Command> all{
        {"file.new", "File", "New", "Ctrl+N"},
        {"file.open", "File", "Open", "Ctrl+O"},
        {"file.save", "File", "Save", "Ctrl+S"},
        {"file.save_as", "File", "Save As", "Ctrl+Shift+S"},
        {"file.export_svg", "File", "Export SVG", "Ctrl+Shift+E"},
        {"file.export_png", "File", "Export PNG", "Ctrl+Alt+E"},
        {"file.export_pdf", "File", "Export PDF", ""},
        {"file.export_pdf_all", "File", "Export PDF, All Artboards", ""},
        {"file.exit", "File", "Exit", ""},
        {"edit.undo", "Edit", "Undo", "Ctrl+Z"},
        {"edit.redo", "Edit", "Redo", "Ctrl+Y"},
        {"edit.cut", "Edit", "Cut", "Ctrl+X"},
        {"edit.copy", "Edit", "Copy", "Ctrl+C"},
        {"edit.copy_as_image", "Edit", "Copy as Image", ""},
        {"edit.paste", "Edit", "Paste", "Ctrl+V"},
        {"edit.paste_in_place", "Edit", "Paste in Place", "Ctrl+Shift+V"},
        {"edit.paste_in_front", "Edit", "Paste in Front", "Ctrl+F"},
        {"edit.paste_in_back", "Edit", "Paste in Back", "Ctrl+B"},
        {"edit.paste_on_all_artboards", "Edit", "Paste on All Artboards", "Ctrl+Alt+Shift+V"},
        {"edit.duplicate", "Edit", "Duplicate", "Ctrl+Alt+D"},
        {"edit.delete", "Edit", "Delete", "Del"},
        {"edit.select_all", "Edit", "Select All", "Ctrl+A"},
        {"edit.deselect", "Edit", "Deselect", "Ctrl+Shift+A"},
        {"edit.preferences", "Edit", "Preferences", "Ctrl+K"},
        {"edit.shortcuts", "Edit", "Keyboard Shortcuts", "Ctrl+Alt+Shift+K"},
        {"transform.again", "Transform", "Transform Again", "Ctrl+D"},
        {"transform.move", "Transform", "Move", "Ctrl+Shift+M"},
        {"transform.rotate", "Transform", "Rotate", ""},
        {"transform.scale", "Transform", "Scale", ""},
        {"transform.reflect", "Transform", "Reflect", ""},
        {"transform.shear", "Transform", "Shear", ""},
        {"transform.each", "Transform", "Transform Each", "Ctrl+Alt+Shift+D"},
        {"object.group", "Object", "Group", "Ctrl+G"},
        {"object.ungroup", "Object", "Ungroup", "Ctrl+Shift+G"},
        {"object.bring_to_front", "Object", "Bring to Front", "Ctrl+Shift+]"},
        {"object.bring_forward", "Object", "Bring Forward", "Ctrl+]"},
        {"object.send_backward", "Object", "Send Backward", "Ctrl+["},
        {"object.send_to_back", "Object", "Send to Back", "Ctrl+Shift+["},
        {"object.flip_horizontal", "Object", "Flip Horizontal", ""},
        {"object.flip_vertical", "Object", "Flip Vertical", ""},
        {"object.rotate_cw", "Object", "Rotate 90 Clockwise", ""},
        {"object.rotate_ccw", "Object", "Rotate 90 Counterclockwise", ""},
        {"object.make_clip", "Object", "Make Clipping Mask", "Ctrl+7"},
        {"object.release_clip", "Object", "Release Clipping Mask", "Ctrl+Alt+7"},
        {"object.make_compound", "Object", "Make Compound Path", "Ctrl+8"},
        {"object.release_compound", "Object", "Release Compound Path", "Ctrl+Alt+8"},
        {"object.create_outlines", "Object", "Create Outlines", "Ctrl+Shift+O"},
        {"object.join", "Object", "Join", "Ctrl+J"},
        {"object.simplify", "Object", "Simplify", ""},
        {"object.offset_path", "Object", "Offset Path", ""},
        {"object.average_horizontal", "Object", "Average Horizontally", ""},
        {"object.average_vertical", "Object", "Average Vertically", ""},
        {"object.average_both", "Object", "Average Both", ""},
        {"object.divide_below", "Object", "Divide Objects Below", ""},
        {"object.split_grid", "Object", "Split Into Grid", ""},
        {"object.clean_up", "Object", "Clean Up", ""},
    };
    for (const char* name : {"Inverse", "Same Fill Color", "Same Stroke Color", "Same Stroke Width", "Same Opacity",
                             "Same Blend Mode", "Same Type", "Save Selection", "Delete Saved Selection"})
        all.push_back({"select." + slug(name), "Select", name, ""});
    for (const char* name : {"Unite", "Subtract", "Intersect", "Exclude", "Divide", "Trim", "Merge", "Crop",
                             "Outline", "Minus Back", "Outline Stroke"})
        all.push_back({"pathfinder." + slug(name), "Pathfinder", name, ""});
    for (const char* name : {"Left", "Horizontal Center", "Right", "Top", "Vertical Center", "Bottom", "Distribute Left",
                             "Distribute Horizontal Center", "Distribute Right", "Distribute Top", "Distribute Vertical Center",
                             "Distribute Bottom", "Distribute Horizontal Spacing", "Distribute Vertical Spacing",
                             "To Selection", "To Artboard", "To Key Object"})
        all.push_back({"align." + slug(name), "Align", name, ""});
    for (const auto& blend : kBlendModes)
        all.push_back({"blend." + slug(blend.label), "Blend", blend.label, ""});
    const std::vector<Command> view{
        {"view.zoom_in", "View", "Zoom In", "Ctrl+="},
        {"view.zoom_out", "View", "Zoom Out", "Ctrl+-"},
        {"view.actual_size", "View", "Actual Size", "Ctrl+1"},
        {"view.fit_artboard", "View", "Fit Artboard", "Ctrl+0"},
        {"view.fit_all", "View", "Fit All Artboards", "Ctrl+Alt+0"},
        {"view.outline", "View", "Outline", "Ctrl+Shift+Y"},
        {"view.rulers", "View", "Show Rulers", "Ctrl+R"},
        {"view.grid", "View", "Show Grid", "Ctrl+'"},
        {"view.guides", "View", "Show Guides", "Ctrl+;"},
        {"view.snap", "View", "Snap to Guides and Points", "Ctrl+Shift+;"},
        {"view.clear_guides", "View", "Clear Guides", ""},
        {"style.toggle_target", "Style", "Switch Fill / Stroke", "X"},
        {"style.swap", "Style", "Swap Fill and Stroke", "Shift+X"},
        {"style.none", "Style", "No Paint", "/"},
        {"style.stroke_narrower", "Style", "Thinner Stroke", "["},
        {"style.stroke_wider", "Style", "Thicker Stroke", "]"},
    };
    all.insert(all.end(), view.begin(), view.end());
    for (const ToolInfo& t : kToolInfos)
        all.push_back({toolCommand(t.id), "Tool", t.name, (t.shift ? std::string("Shift+") : std::string()) + t.key});
    for (const PanelInfo& p : kPanelInfos)
        all.push_back({"window." + std::string(p.key), "Window", p.title, ""});
    all.push_back({"window.reset_panels", "Window", "Reset Panel Layout", ""});
    return all;
}
} // namespace detail

inline const std::vector<Command>& all()
{
    static const std::vector<Command> list = detail::build();
    return list;
}

inline const Command* find(std::string_view id)
{
    for (const Command& c : all())
        if (c.id == id)
            return &c;
    return nullptr;
}
} // namespace commands
