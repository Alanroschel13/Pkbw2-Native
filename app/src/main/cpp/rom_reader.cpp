#include "rom_reader.h"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr std::size_t header_size = 0x40;
constexpr std::uint32_t minimum_image_offset = 0x200;

bool read_at(int fd, std::uint8_t* data, std::size_t length, off_t offset) {
    while (length != 0) {
        const auto count = pread(fd, data, length, offset);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        data += count;
        length -= static_cast<std::size_t>(count);
        offset += count;
    }
    return true;
}

std::uint32_t little_endian(const std::uint8_t* bytes) {
    return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8)
        | (std::uint32_t{bytes[2]} << 16) | (std::uint32_t{bytes[3]} << 24);
}
}  // namespace

RomAccess check_rom_access(int fd) {
    struct stat info {};
    if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)) {
        return RomAccess::unavailable;
    }
    if (info.st_size < static_cast<off_t>(header_size)) {
        return RomAccess::invalid_layout;
    }

    std::array<std::uint8_t, header_size> header {};
    if (!read_at(fd, header.data(), header.size(), 0)) {
        return RomAccess::unavailable;
    }
    // ARM9 and ARM7 image records start at 0x20 and 0x30. The image size
    // is the fourth word of each record.
    for (const std::size_t record : {0x20, 0x30}) {
        const auto offset = little_endian(header.data() + record);
        const auto size = little_endian(header.data() + record + 12);
        const auto end = std::uint64_t{offset} + size;
        if (offset < minimum_image_offset || size == 0 ||
            end > static_cast<std::uint64_t>(info.st_size)) {
            return RomAccess::invalid_layout;
        }
        std::uint8_t byte;
        if (!read_at(fd, &byte, 1, static_cast<off_t>(offset)) ||
            !read_at(fd, &byte, 1, static_cast<off_t>(end - 1))) {
            return RomAccess::unavailable;
        }
    }
    return RomAccess::readable;
}
