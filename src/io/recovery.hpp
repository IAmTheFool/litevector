#pragma once
// The recovery folder: copies of unsaved documents, kept so that a crash does not
// lose them. Each running LiteVector owns one "slot", held by a locked file; a
// copy whose slot nobody holds was left behind and can be offered at start.
//
//   <stem>.litevector  the document    <stem>.from  where it was saved, if ever
//   <stem>.lock        locked while its owner runs

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
#include <vector>
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif
#include "io/litevector_file.hpp"

namespace recovery
{
// Empty when the system names no home: then nothing is kept.
inline std::string defaultDirectory()
{
    namespace fs = std::filesystem;
#if defined(_WIN32)
    // MSVC calls getenv unsafe (C4996). It is only read here, once, at start.
#pragma warning(suppress : 4996)
    if (const char* base = std::getenv("LOCALAPPDATA")) // NOLINT(concurrency-mt-unsafe): read at start
        return (fs::path(base) / "LiteVector" / "recovery").string();
#else
    if (const char* base = std::getenv("XDG_STATE_HOME"); base && *base) // NOLINT(concurrency-mt-unsafe)
        return (fs::path(base) / "litevector" / "recovery").string();
    if (const char* home = std::getenv("HOME")) // NOLINT(concurrency-mt-unsafe)
        return (fs::path(home) / ".local/state/litevector/recovery").string();
#endif
    return {};
}

class Slot
{
public:
    // Takes the slot `stem` (a path without extension), or null when another
    // owner holds it.
    static std::unique_ptr<Slot> take(const std::string& stem)
    {
        const std::string lock = stem + ".lock";
        int fd = -1;
#if defined(_WIN32)
        if (_sopen_s(&fd, lock.c_str(), _O_CREAT | _O_RDWR, _SH_DENYRW, _S_IREAD | _S_IWRITE) != 0)
            return nullptr;
#else
        fd = ::open(lock.c_str(), O_CREAT | O_RDWR, 0600);
        if (fd < 0)
            return nullptr;
        if (::flock(fd, LOCK_EX | LOCK_NB) != 0)
        {
            ::close(fd);
            return nullptr;
        }
#endif
        return std::unique_ptr<Slot>(new Slot(stem, fd));
    }

    // A new slot of this process in `directory`, which is made if needed.
    static std::unique_ptr<Slot> create(const std::string& directory)
    {
        if (directory.empty())
            return nullptr;
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
#if defined(_WIN32)
        const int pid = _getpid();
#else
        const int pid = static_cast<int>(::getpid());
#endif
        const auto now = std::chrono::system_clock::now().time_since_epoch().count();
        return take((std::filesystem::path(directory) / (std::to_string(now) + "-" + std::to_string(pid))).string());
    }

    Slot(const Slot&) = delete;
    Slot& operator=(const Slot&) = delete;

    // Releases the slot. A copy in it stays, to be found at the next start.
    ~Slot()
    {
#if defined(_WIN32)
        _close(fd_);
#else
        ::close(fd_);
#endif
        std::error_code ec; // the paths were made before: nothing here can throw
        if (!std::filesystem::exists(document_, ec))
            std::filesystem::remove(lock_, ec);
    }

    std::string documentPath() const { return stem_ + ".litevector"; }

    // Where the document was saved; empty if it never was.
    std::string originalPath() const
    {
        std::ifstream in(stem_ + ".from", std::ios::binary);
        std::string path;
        std::getline(in, path);
        return path;
    }

    bool write(const DrawingSnapshot& snapshot, const std::string& original) const
    {
        std::ofstream(stem_ + ".from", std::ios::binary | std::ios::trunc) << original;
        return litevector::save(snapshot, documentPath()); // atomic
    }

    void removeCopy() const
    {
        std::error_code ec;
        std::filesystem::remove(documentPath(), ec);
        std::filesystem::remove(stem_ + ".from", ec);
    }

private:
    Slot(std::string stem, int fd)
        : stem_(std::move(stem)), document_(stem_ + ".litevector"), lock_(stem_ + ".lock"), fd_(fd)
    {
    }

    std::string stem_;
    std::filesystem::path document_, lock_;
    int fd_;
};

// The copies nobody owns, newest first. They are held until the returned slots go.
inline std::vector<std::unique_ptr<Slot>> findLeftBehind(const std::string& directory)
{
    namespace fs = std::filesystem;
    std::vector<std::pair<fs::file_time_type, std::unique_ptr<Slot>>> found;
    std::error_code ec;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
    {
        if (it->path().extension() != ".litevector")
            continue;
        fs::path stem = it->path();
        stem.replace_extension();
        if (auto slot = Slot::take(stem.string()))
        {
            std::error_code timeError;
            found.emplace_back(it->last_write_time(timeError), std::move(slot));
        }
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<std::unique_ptr<Slot>> out;
    for (auto& f : found)
        out.push_back(std::move(f.second));
    return out;
}
} // namespace recovery
