#include "export/output_modes_internal.hpp"

#include "core/crc32.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace gba::output_modes::detail {
namespace {

// Function: add_capacity
bool add_capacity(std::size_t& total,
                   std::size_t amount,
                   std::size_t maximum) {
    if (total > maximum || amount > maximum - total) return false;
    total += amount;
    return true;
}

} // namespace

// Function: store_zip
std::vector<std::uint8_t> store_zip(const std::vector<ZipItem>& items) {
    struct Central {
        const ZipItem* item;
        std::uint32_t crc;
        std::uint32_t offset;
    };
    std::vector<Central> central;
    if (items.size() <= central.max_size()) central.reserve(items.size());
    std::vector<std::uint8_t> out;
    std::size_t capacity = 22U;
    bool complete_size = true;
    for (const ZipItem& item : items) {
        if (!add_capacity(capacity, 76U, out.max_size()) ||
            !add_capacity(capacity, item.name.size(), out.max_size()) ||
            !add_capacity(capacity, item.name.size(), out.max_size()) ||
            !add_capacity(capacity, item.data.size(), out.max_size())) {
            complete_size = false;
            break;
        }
    }
    if (complete_size && capacity <= out.max_size()) out.reserve(capacity);
    for (const ZipItem& item : items) {
        Central record{&item, gba::crc32(item.data.data(), item.data.size()),
                       static_cast<std::uint32_t>(out.size())};
        append_u32(out, 0x04034B50U);
        append_u16(out, 20U);
        append_u16(out, 0x0800U);
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u32(out, record.crc);
        append_u32(out, static_cast<std::uint32_t>(item.data.size()));
        append_u32(out, static_cast<std::uint32_t>(item.data.size()));
        append_u16(out, static_cast<std::uint16_t>(item.name.size()));
        append_u16(out, 0U);
        append_bytes(out, item.name);
        append_bytes(out, item.data);
        central.push_back(std::move(record));
    }
    const std::uint32_t central_offset = static_cast<std::uint32_t>(out.size());
    for (const Central& record : central) {
        append_u32(out, 0x02014B50U);
        append_u16(out, 20U);
        append_u16(out, 20U);
        append_u16(out, 0x0800U);
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u32(out, record.crc);
        append_u32(out, static_cast<std::uint32_t>(record.item->data.size()));
        append_u32(out, static_cast<std::uint32_t>(record.item->data.size()));
        append_u16(out, static_cast<std::uint16_t>(record.item->name.size()));
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u16(out, 0U);
        append_u32(out, 0U);
        append_u32(out, record.offset);
        append_bytes(out, record.item->name);
    }
    const std::uint32_t central_size =
        static_cast<std::uint32_t>(out.size()) - central_offset;
    append_u32(out, 0x06054B50U);
    append_u16(out, 0U);
    append_u16(out, 0U);
    append_u16(out, static_cast<std::uint16_t>(central.size()));
    append_u16(out, static_cast<std::uint16_t>(central.size()));
    append_u32(out, central_size);
    append_u32(out, central_offset);
    append_u16(out, 0U);
    return out;
}

} // namespace gba::output_modes::detail
