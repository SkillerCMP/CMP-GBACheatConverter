#include "core/crc32.hpp"

#include <array>

namespace gba {
namespace {

// Function: make_crc32_table
constexpr std::array<std::uint32_t, 256U> make_crc32_table() {
    std::array<std::uint32_t, 256U> table{};
    for (std::size_t index = 0U; index < table.size(); ++index) {
        std::uint32_t value = static_cast<std::uint32_t>(index);
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            value = (value >> 1U) ^
                (0xEDB88320U & (0U - (value & 1U)));
        }
        table[index] = value;
    }
    return table;
}

constexpr auto kCrc32Table = make_crc32_table();

} // namespace

// Function: crc32
std::uint32_t crc32(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t index = 0U; index < size; ++index) {
        crc = (crc >> 8U) ^ kCrc32Table[(crc ^ bytes[index]) & 0xFFU];
    }
    return ~crc;
}

} // namespace gba
