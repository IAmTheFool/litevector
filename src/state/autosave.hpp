#pragma once
// Keeps a recovery copy of the unsaved document (tick), removes it when there is
// nothing to lose, and offers the copies a crash left behind. The write runs on
// the worker pool when there is one, on a snapshot.

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "io/recovery.hpp"
#include "state/app_state.hpp"

class Autosave
{
public:
    explicit Autosave(std::string directory) : directory_(std::move(directory)) {}

    void usePool(workers::WorkerPool* pool) { pool_ = pool; }

    // Every so often: writes a copy if the document changed since the last one.
    void tick(AppState& s)
    {
        dropIfSaved(s);
        const Key key{s.generation(), s.drawing.revision()};
        if (!s.dirty() || written_ == key)
            return;
        if (!shared_->slot)
        {
            std::lock_guard lock(shared_->mutex);
            shared_->slot = recovery::Slot::create(directory_);
        }
        if (!shared_->slot)
            return;
        written_ = key;
        auto job = [shared = shared_, epoch = shared_->epoch, snap = s.drawing.snapshot(), path = s.currentPath]
        {
            std::lock_guard lock(shared->mutex);
            // Saved or discarded since this was queued: nothing to keep.
            return epoch != shared->epoch || shared->slot->write(snap, path);
        };
        auto done = [this, &s](workers::Outcome<bool> r)
        {
            if (r.value_or(false))
                return;
            written_.reset(); // try again next time
            s.notice.set("Could not write the recovery copy");
        };
        if (pool_)
            pool_->submit(std::move(job), std::move(done));
        else
            done(workers::runCaught(job));
    }

    // Cheap: once per frame, so the copy goes as soon as the document is saved.
    void dropIfSaved(const AppState& s)
    {
        if (!s.dirty() && written_)
            discard();
    }

    // Removes this document's copy. Also for a normal exit.
    void discard()
    {
        written_.reset();
        std::lock_guard lock(shared_->mutex);
        ++shared_->epoch;
        if (shared_->slot)
            shared_->slot->removeCopy();
    }

    // ---- what was left behind ----
    void findLeftBehind() { left_ = recovery::findLeftBehind(directory_); }
    bool hasLeftBehind() const { return !left_.empty(); }
    std::string leftBehindName() const
    {
        const std::string original = left_.empty() ? std::string{} : left_.front()->originalPath();
        return original.empty() ? "An untitled drawing" : baseName(original);
    }

    // Opens the newest copy, as unsaved work. Its slot becomes this one's.
    bool recover(AppState& s)
    {
        if (left_.empty())
            return false;
        std::unique_ptr<recovery::Slot> slot = std::move(left_.front());
        left_.erase(left_.begin());
        auto loaded = litevector::loadFile(slot->documentPath());
        if (!loaded)
        {
            s.notice.set("Could not read the recovery copy");
            return false; // left on disk
        }
        const std::string original = slot->originalPath();
        discard();
        s.adoptLoaded(std::move(*loaded), original);
        if (original.empty())
            s.title = "Untitled";
        s.markUnsaved();
        s.resetLayersView();
        s.showNewDocument();
        s.notice.set("Recovered " + s.title);
        std::lock_guard lock(shared_->mutex);
        shared_->slot = std::move(slot);
        written_ = Key{s.generation(), s.drawing.revision()};
        return true;
    }

    // Throws the newest copy away.
    void discardLeftBehind()
    {
        if (left_.empty())
            return;
        left_.front()->removeCopy();
        left_.erase(left_.begin());
    }

private:
    struct Shared // with the writing job
    {
        std::mutex mutex;
        std::unique_ptr<recovery::Slot> slot;
        unsigned epoch = 0;
    };
    using Key = std::pair<unsigned, unsigned>; // generation, revision

    std::string directory_;
    std::shared_ptr<Shared> shared_ = std::make_shared<Shared>();
    std::optional<Key> written_; // what the copy on disk (or queued) holds
    std::vector<std::unique_ptr<recovery::Slot>> left_;
    workers::WorkerPool* pool_ = nullptr;
};
