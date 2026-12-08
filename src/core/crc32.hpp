#pragma once

#include <cstddef>
#include <cstdint>

namespace gba {

std::uint32_t crc32(const void* data, std::size_t size);

} // namespace gba
