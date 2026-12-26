// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

// Online::Zip::ReadAll for Android, where there is no Qt for the desktop QuaZip version.
// Only what BCAT packages need: stored and deflated entries, no ZIP64.

#include <cstdint>
#include <stdexcept>

#include <zlib.h>

#include "yuzu/online/online_zip.h"

namespace Online::Zip {

std::vector<Entry> ReadAll(std::span<const unsigned char> bytes, std::size_t max_total,
                           std::size_t max_entries) {
    const auto need = [&](std::size_t offset, std::size_t size) {
        if (offset > bytes.size() || size > bytes.size() - offset) {
            throw std::runtime_error("Truncated ZIP");
        }
    };
    const auto u16 = [&](std::size_t offset) -> std::uint32_t {
        need(offset, 2);
        return bytes[offset] | (bytes[offset + 1] << 8);
    };
    const auto u32 = [&](std::size_t offset) -> std::uint32_t {
        return u16(offset) | (u16(offset + 2) << 16);
    };

    // End of central directory: the last record, followed only by a comment of up to 64 KiB.
    if (bytes.size() < 22) {
        throw std::runtime_error("Cannot open ZIP");
    }
    std::size_t end = bytes.size() - 22;
    const std::size_t lowest = end > 0xFFFF ? end - 0xFFFF : 0;
    while (u32(end) != 0x06054b50) {
        if (end == lowest) {
            throw std::runtime_error("Cannot open ZIP");
        }
        --end;
    }
    const std::size_t count = u16(end + 10);
    std::size_t record = u32(end + 16);
    if (count == 0xFFFF || count > max_entries) {
        throw std::runtime_error("Too many ZIP entries");
    }

    std::vector<Entry> entries;
    std::size_t total = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (u32(record) != 0x02014b50) {
            throw std::runtime_error("Invalid ZIP archive");
        }
        const std::uint32_t flags = u16(record + 8);
        const std::uint32_t method = u16(record + 10);
        const std::uint32_t crc = u32(record + 16);
        const std::size_t packed = u32(record + 20);
        const std::size_t size = u32(record + 24);
        const std::size_t name_length = u16(record + 28);
        const std::uint32_t unix_mode = u32(record + 38) >> 16;
        const std::size_t local = u32(record + 42);
        need(record + 46, name_length);

        Entry entry;
        entry.name.assign(reinterpret_cast<const char*>(bytes.data()) + record + 46, name_length);
        entry.encrypted = (flags & 0x1) != 0;
        entry.symlink = (unix_mode & 0170000) == 0120000;
        record += 46 + name_length + u16(record + 30) + u16(record + 32);

        if (!entry.name.empty() && (entry.name.back() == '/' || entry.name.back() == '\\')) {
            entry.directory = true;
            entry.name.pop_back();
        } else if (!entry.encrypted && !entry.symlink) {
            if (size > max_total - total) {
                throw std::runtime_error("ZIP expands beyond the size limit");
            }
            if (u32(local) != 0x04034b50) {
                throw std::runtime_error("Invalid ZIP entry");
            }
            const std::size_t data = local + 30 + u16(local + 26) + u16(local + 28);
            need(data, packed);
            entry.data.resize(size);
            if (method == 0 && packed == size) {
                entry.data.assign(bytes.begin() + data, bytes.begin() + data + packed);
            } else if (method == 8) {
                z_stream stream{};
                if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
                    throw std::runtime_error("Cannot inflate ZIP entry");
                }
                unsigned char spare = 0;
                stream.next_in = const_cast<unsigned char*>(bytes.data() + data);
                stream.avail_in = static_cast<uInt>(packed);
                stream.next_out = size ? entry.data.data() : &spare;
                stream.avail_out = static_cast<uInt>(size ? size : 1);
                const int result = inflate(&stream, Z_FINISH);
                const bool complete = result == Z_STREAM_END && stream.total_out == size;
                inflateEnd(&stream);
                if (!complete) {
                    throw std::runtime_error("Corrupt ZIP entry (inflate error)");
                }
            } else {
                throw std::runtime_error("Unsupported ZIP compression");
            }
            const auto actual = crc32(0L, entry.data.empty() ? Z_NULL : entry.data.data(),
                                      static_cast<uInt>(entry.data.size()));
            if (!entry.data.empty() && actual != crc) {
                throw std::runtime_error("Corrupt ZIP entry (CRC error)");
            }
            total += size;
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

} // namespace Online::Zip
