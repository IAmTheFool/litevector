#pragma once
#include <algorithm>
#include <memory>
#include <unordered_map>
#include "liteui.hpp"
#include "core/raster/thumbnail.hpp"

// The pictures of the Layers rows, each drawn again only when the document has
// changed since it was made.
class LayerThumbnails
{
public:
    void draw(CanvasContext& ctx, const Document& doc, unsigned revision, NodeId id, float x, float y, float side)
    {
        Entry& e = entries_[id];
        if (!e.made || e.revision != revision)
        {
            e = {true, revision, nullptr};
            if (const auto picture = raster::thumbnail(doc, id, kPixels))
            {
                auto image = std::make_shared<CanvasImage>(picture->width, picture->height);
                std::copy(picture->rgba.begin(), picture->rgba.end(), image->pixels.begin());
                e.image = std::move(image);
            }
        }
        if (!e.image)
        {
            ctx.setStrokeColor(Color{95, 95, 100});
            ctx.setLineWidth(1);
            ctx.beginPath();
            ctx.rect(x + 0.5f, y + 0.5f, side - 1, side - 1);
            ctx.stroke();
            return;
        }
        ctx.drawImage(*e.image, x, y, side, side);
        // The canvas knows its last image by the address of the pixels. Holding
        // it keeps another picture from being made there and taken for it.
        last_ = e.image;
    }

private:
    static constexpr int kPixels = 36; // twice the size shown, for dense screens
    struct Entry
    {
        bool made = false;
        unsigned revision = 0;
        std::shared_ptr<const CanvasImage> image; // null: nothing to show
    };
    std::unordered_map<NodeId, Entry> entries_;
    std::shared_ptr<const CanvasImage> last_;
};
