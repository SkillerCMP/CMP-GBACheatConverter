#include "test_support.hpp"

#include "core/file_io.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#endif

namespace gba::tests {
namespace {

struct TestDirectory {
    std::filesystem::path path;

    // Function: TestDirectory
    TestDirectory() {
        static std::atomic<unsigned> sequence{0U};
        const auto stamp = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        for (unsigned attempt = 0U; attempt < 128U; ++attempt) {
            path = std::filesystem::temp_directory_path() /
                ("gba-file-io-test-" + std::to_string(stamp) + '-' +
                 std::to_string(sequence.fetch_add(1U)));
            std::error_code error;
            if (std::filesystem::create_directory(path, error)) return;
            if (error && error != std::errc::file_exists) {
                throw std::runtime_error("Unable to create file I/O test directory");
            }
        }
        throw std::runtime_error("Unable to reserve file I/O test directory");
    }

    // Function: ~TestDirectory
    ~TestDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    TestDirectory(const TestDirectory&) = delete;
    TestDirectory& operator=(const TestDirectory&) = delete;
};

// Function: write_fixture
void write_fixture(const std::filesystem::path& path, std::string_view data) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(data.data(), static_cast<std::streamsize>(data.size()));
    output.close();
    require(static_cast<bool>(output), "Unable to write file I/O fixture");
}

// Function: read_fixture
std::string read_fixture(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    require(static_cast<bool>(input), "Unable to read file I/O fixture");
    return std::string(std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>());
}

// Function: directory_names
std::vector<std::filesystem::path> directory_names(
    const std::filesystem::path& path) {
    std::vector<std::filesystem::path> names;
    for (const auto& entry : std::filesystem::directory_iterator(path)) {
        names.push_back(entry.path().filename());
    }
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace

// Function: test_file_io_atomic_save_new_overwrite_and_empty
void test_file_io_atomic_save_new_overwrite_and_empty() {
    TestDirectory directory;
    const auto target = directory.path /
        std::filesystem::u8path(u8"Pok\u00E9mon-\u03A9-\u65E5\u672C.cht");
    const std::string binary("A\0B\r\n", 5U);
    require(file_io::write_file_atomically(target, binary) &&
            read_fixture(target) == binary,
            "Atomic save did not preserve new Unicode-path binary output");

    const std::string replacement(2U * 1024U * 1024U + 17U,
                                   static_cast<char>(0xA5U));
    require(file_io::write_file_atomically(target, replacement) &&
            read_fixture(target) == replacement,
            "Atomic overwrite did not preserve all output bytes");
    require(file_io::write_file_atomically(target, {}) &&
            std::filesystem::file_size(target) == 0U,
            "Atomic overwrite rejected an empty output");

    const auto empty_target = directory.path / "empty.bin";
    require(file_io::write_file_atomically(empty_target, {}) &&
            std::filesystem::file_size(empty_target) == 0U,
            "Atomic save rejected a new empty output");
    require(directory_names(directory.path).size() == 2U,
            "Successful atomic saves left temporary files behind");
}

// Function: test_file_io_atomic_save_failures_preserve_files
void test_file_io_atomic_save_failures_preserve_files() {
    TestDirectory directory;
    const auto target = directory.path / "existing.cht";
    const auto unrelated_temporary = directory.path / "existing.cht.tmp";
    const auto unrelated_backup = directory.path / "existing.cht.bak.tmp";
    write_fixture(target, "original bytes");
    write_fixture(unrelated_temporary, "unrelated temporary");
    write_fixture(unrelated_backup, "unrelated backup");

    require(!file_io::write_file_atomically(
                directory.path / "missing" / "output.cht", "new bytes"),
            "Atomic save unexpectedly created a missing parent directory");
    require(!file_io::write_file_atomically(target / "output.cht", "new bytes") &&
            read_fixture(target) == "original bytes",
            "Failed atomic create changed an existing file");

    const auto existing_directory = directory.path / "existing-directory";
    std::filesystem::create_directory(existing_directory);
    write_fixture(existing_directory / "old.bin", "preserved directory bytes");
    const auto before = directory_names(directory.path);
    require(!file_io::write_file_atomically(existing_directory, "replacement") &&
            read_fixture(existing_directory / "old.bin") ==
                "preserved directory bytes" &&
            directory_names(directory.path) == before,
            "Failed atomic replacement changed its target or left a temporary");

#ifndef _WIN32
    struct rlimit original_limit{};
    require(getrlimit(RLIMIT_FSIZE, &original_limit) == 0,
            "Unable to inspect the file-size limit for save failure testing");
    const auto original_handler = std::signal(SIGXFSZ, SIG_IGN);
    require(original_handler != SIG_ERR,
            "Unable to suppress the file-size signal for save failure testing");
    struct rlimit write_limit = original_limit;
    write_limit.rlim_cur = 0U;
    const int limited = setrlimit(RLIMIT_FSIZE, &write_limit);
    if (limited != 0) std::signal(SIGXFSZ, original_handler);
    require(limited == 0, "Unable to set the save failure test limit");
    const bool saved = file_io::write_file_atomically(target, "new bytes");
    const int restored = setrlimit(RLIMIT_FSIZE, &original_limit);
    const auto restored_handler = std::signal(SIGXFSZ, original_handler);
    require(restored == 0 && restored_handler != SIG_ERR,
            "Unable to restore the save failure test process state");
    require(!saved && read_fixture(target) == "original bytes" &&
            directory_names(directory.path) == before,
            "A failed output write changed the old target or left a temporary");
#endif

    require(read_fixture(target) == "original bytes" &&
            read_fixture(unrelated_temporary) == "unrelated temporary" &&
            read_fixture(unrelated_backup) == "unrelated backup" &&
            directory_names(directory.path) == before,
            "Atomic save failure removed unrelated temporary or backup files");
}

} // namespace gba::tests
