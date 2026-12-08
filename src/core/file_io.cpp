#include "core/file_io.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace gba::file_io {
namespace {

#ifdef _WIN32
using FileHandle = HANDLE;
const FileHandle kInvalidFile = INVALID_HANDLE_VALUE;
#else
using FileHandle = int;
constexpr FileHandle kInvalidFile = -1;
#endif

enum class OpenResult {
    Created,
    Exists,
    Failed
};

// Function: process_id
std::uint64_t process_id() noexcept {
#ifdef _WIN32
    return static_cast<std::uint64_t>(GetCurrentProcessId());
#else
    return static_cast<std::uint64_t>(getpid());
#endif
}

// Function: open_exclusive
OpenResult open_exclusive(const std::filesystem::path& path,
                          FileHandle& file) noexcept {
#ifdef _WIN32
    file = CreateFileW(path.c_str(), GENERIC_WRITE, 0U, nullptr, CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != kInvalidFile) return OpenResult::Created;
    const DWORD error = GetLastError();
    return error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS
        ? OpenResult::Exists : OpenResult::Failed;
#else
    file = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (file != kInvalidFile) return OpenResult::Created;
    return errno == EEXIST ? OpenResult::Exists : OpenResult::Failed;
#endif
}

// Function: close_file
bool close_file(FileHandle& file) noexcept {
    const FileHandle opened = file;
    file = kInvalidFile;
#ifdef _WIN32
    return CloseHandle(opened) != FALSE;
#else
    return close(opened) == 0;
#endif
}

// Function: write_and_flush
bool write_and_flush(FileHandle file, std::string_view data) noexcept {
    constexpr std::size_t kChunkSize = 1024U * 1024U;
    while (!data.empty()) {
        const std::size_t count = std::min(data.size(), kChunkSize);
#ifdef _WIN32
        DWORD written = 0U;
        if (WriteFile(file, data.data(), static_cast<DWORD>(count),
                      &written, nullptr) == FALSE || written == 0U) {
            return false;
        }
        data.remove_prefix(static_cast<std::size_t>(written));
#else
        const ssize_t written = write(file, data.data(), count);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) return false;
        data.remove_prefix(static_cast<std::size_t>(written));
#endif
    }
#ifdef _WIN32
    return FlushFileBuffers(file) != FALSE;
#else
    int result;
    do {
        result = fsync(file);
    } while (result < 0 && errno == EINTR);
    return result == 0;
#endif
}

// Function: replace_file
bool replace_file(const std::filesystem::path& temporary,
                  const std::filesystem::path& target) noexcept {
#ifdef _WIN32
    return MoveFileExW(temporary.c_str(), target.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
        != FALSE;
#else
    return rename(temporary.c_str(), target.c_str()) == 0;
#endif
}

// Function: discard_temporary
void discard_temporary(const std::filesystem::path& path) noexcept {
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

} // namespace

// Function: write_file_atomically
bool write_file_atomically(const std::filesystem::path& target,
                           std::string_view data) noexcept {
    FileHandle file = kInvalidFile;
    std::filesystem::path temporary;
    bool owns_temporary = false;
    bool replaced = false;
    try {
        if (target.empty() || target.filename().empty()) return false;
        const std::filesystem::path parent = target.has_parent_path()
            ? target.parent_path() : std::filesystem::path(".");
        static std::atomic<std::uint64_t> sequence{0U};
        static const std::uint64_t instance = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        const std::string prefix = "gba-cheat-save-" +
            std::to_string(process_id()) + '-' + std::to_string(instance) + '-';
        for (unsigned attempt = 0U; attempt < 128U; ++attempt) {
            temporary = parent / (prefix +
                std::to_string(sequence.fetch_add(1U, std::memory_order_relaxed)) +
                ".tmp");
            const OpenResult opened = open_exclusive(temporary, file);
            if (opened == OpenResult::Created) {
                owns_temporary = true;
                break;
            }
            if (opened == OpenResult::Failed) return false;
        }
        if (!owns_temporary) return false;

        const bool written = write_and_flush(file, data);
        const bool closed = close_file(file);
        if (written && closed) {
            std::error_code error;
            const std::uintmax_t size =
                std::filesystem::file_size(temporary, error);
            if (!error && size == static_cast<std::uintmax_t>(data.size())) {
                replaced = replace_file(temporary, target);
            }
        }
    } catch (...) {
    }
    if (file != kInvalidFile) close_file(file);
    if (owns_temporary && !replaced) discard_temporary(temporary);
    return replaced;
}

} // namespace gba::file_io
