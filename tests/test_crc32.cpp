#include "test_support.hpp"

#include "core/crc32.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gba::tests {
namespace {

// Function: reference_crc32
std::uint32_t reference_crc32(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t index = 0U; index < size; ++index) {
        crc ^= bytes[index];
        for (unsigned bit = 0U; bit < 8U; ++bit) {
            crc = (crc & 1U) != 0U
                ? (crc >> 1U) ^ 0xEDB88320U : crc >> 1U;
        }
    }
    return ~crc;
}

} // namespace

// Function: test_crc32_known_vectors
void test_crc32_known_vectors() {
    const std::string empty;
    const std::string digits = "123456789";
    require(gba::crc32(nullptr, 0U) == 0U &&
                gba::crc32(empty.data(), empty.size()) == 0U &&
                gba::crc32(digits.data(), digits.size()) == 0xCBF43926U,
            "CRC32 changed the empty or standard check vector");

    std::vector<std::uint8_t> all_bytes(256U);
    for (std::size_t index = 0U; index < all_bytes.size(); ++index) {
        all_bytes[index] = static_cast<std::uint8_t>(index);
    }
    const std::string binary_text(all_bytes.begin(), all_bytes.end());
    require(gba::crc32(all_bytes.data(), all_bytes.size()) == 0x29058C73U &&
                gba::crc32(binary_text.data(), binary_text.size()) == 0x29058C73U,
            "CRC32 changed signed-char or all-byte binary handling");

    const std::vector<std::uint8_t> zeros(32U, 0U);
    const std::uint8_t high_byte = 0xFFU;
    const std::string embedded_nuls("\0\x80\xFF\x7F\0\x01", 6U);
    require(gba::crc32(zeros.data(), zeros.size()) == 0x190A55ADU &&
                gba::crc32(&high_byte, 1U) == 0xFF000000U &&
                gba::crc32(embedded_nuls.data(), embedded_nuls.size()) == 0xF68B083BU,
            "CRC32 changed zero-byte, high-byte, or embedded-NUL vectors");
}

// Function: test_crc32_reference_differential
void test_crc32_reference_differential() {
    std::uint32_t state = 0xC0DE3218U;
    std::vector<std::uint8_t> data(65539U);
    for (std::uint8_t& byte : data) {
        state = state * 1664525U + 1013904223U;
        byte = static_cast<std::uint8_t>(state >> 24U);
    }

    const std::size_t lengths[] = {
        0U, 1U, 2U, 3U, 4U, 7U, 8U, 15U, 16U, 31U, 32U,
        63U, 64U, 127U, 128U, 255U, 256U, 257U, 511U, 512U,
        1023U, 1024U, 4095U, 4096U, 65535U, 65536U};
    const std::size_t offsets[] = {0U, 1U, 3U};
    for (const std::size_t length : lengths) {
        for (const std::size_t offset : offsets) {
            const std::uint8_t* bytes = data.data() + offset;
            require(gba::crc32(bytes, length) == reference_crc32(bytes, length),
                    "CRC32 differs from the bitwise reference at length " +
                        std::to_string(length) + " and offset " + std::to_string(offset));
        }
    }

    for (unsigned sample = 0U; sample < 128U; ++sample) {
        state = state * 1664525U + 1013904223U;
        const std::size_t length = static_cast<std::size_t>(state & 0x1FFFU);
        state = state * 1664525U + 1013904223U;
        const std::size_t offset = static_cast<std::size_t>(state & 0xFFU);
        const std::uint8_t* bytes = data.data() + offset;
        require(gba::crc32(bytes, length) == reference_crc32(bytes, length),
                "CRC32 differs from the bitwise reference for random binary data");
    }
}

} // namespace gba::tests
