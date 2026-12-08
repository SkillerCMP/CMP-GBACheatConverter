#pragma once

#include <filesystem>
#include <string_view>

namespace gba::file_io {

bool write_file_atomically(const std::filesystem::path& target,
                           std::string_view data) noexcept;

} // namespace gba::file_io
