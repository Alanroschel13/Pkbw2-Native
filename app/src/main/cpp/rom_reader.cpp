#include "rom_reader.h"

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr std::size_t header_size = 0x50;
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

struct RomHeader {
    std::array<std::uint8_t, header_size> bytes {};
    std::uint64_t length = 0;
};

RomAccess load_header(int fd, RomHeader& header) {
    struct stat info {};
    if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)) {
        return RomAccess::unavailable;
    }
    if (info.st_size < static_cast<off_t>(header_size)) {
        return RomAccess::invalid_layout;
    }
    header.length = static_cast<std::uint64_t>(info.st_size);
    return read_at(fd, header.bytes.data(), header.bytes.size(), 0)
        ? RomAccess::readable : RomAccess::unavailable;
}

bool valid_region(std::uint32_t offset, std::uint32_t size, std::uint64_t length) {
    return offset >= minimum_image_offset && size != 0 &&
        std::uint64_t{offset} + size <= length;
}

RomAccess read_file(int fd, const RomHeader& header, std::uint32_t file_id,
                    std::uint32_t offset, std::uint8_t* destination, std::size_t size) {
    constexpr std::uint32_t entry_size = 8;
    const auto fat_offset = little_endian(header.bytes.data() + 0x48);
    const auto fat_size = little_endian(header.bytes.data() + 0x4c);
    if (!valid_region(fat_offset, fat_size, header.length) ||
        fat_size % entry_size != 0 || file_id >= fat_size / entry_size) {
        return RomAccess::invalid_layout;
    }

    std::array<std::uint8_t, entry_size> entry {};
    const auto entry_offset = std::uint64_t{fat_offset} + std::uint64_t{file_id} * entry_size;
    if (!read_at(fd, entry.data(), entry.size(), static_cast<off_t>(entry_offset))) {
        return RomAccess::unavailable;
    }
    const auto begin = little_endian(entry.data());
    const auto end = little_endian(entry.data() + 4);
    if (begin < minimum_image_offset || end < begin || end > header.length ||
        offset > end - begin || size > end - begin - offset) {
        return RomAccess::invalid_layout;
    }
    return read_at(fd, destination, size, static_cast<off_t>(std::uint64_t{begin} + offset))
        ? RomAccess::readable : RomAccess::unavailable;
}
}  // namespace

RomAccess read_rom_file(int fd, std::uint32_t file_id, std::uint32_t offset,
                        std::uint8_t* destination, std::size_t size) {
    if (destination == nullptr && size != 0) {
        return RomAccess::unavailable;
    }
    RomHeader header;
    const auto result = load_header(fd, header);
    return result == RomAccess::readable
        ? read_file(fd, header, file_id, offset, destination, size) : result;
}

RomAccess check_rom_access(int fd) {
    RomHeader header;
    const auto result = load_header(fd, header);
    if (result != RomAccess::readable) {
        return result;
    }
    // ARM9 and ARM7 image records start at 0x20 and 0x30. The image size
    // is the fourth word of each record.
    for (const std::size_t record : {0x20, 0x30}) {
        const auto offset = little_endian(header.bytes.data() + record);
        const auto size = little_endian(header.bytes.data() + record + 12);
        const auto end = std::uint64_t{offset} + size;
        if (!valid_region(offset, size, header.length)) {
            return RomAccess::invalid_layout;
        }
        std::uint8_t byte;
        if (!read_at(fd, &byte, 1, static_cast<off_t>(offset)) ||
            !read_at(fd, &byte, 1, static_cast<off_t>(end - 1))) {
            return RomAccess::unavailable;
        }
    }
    // Read the first file through the same path available to the runtime.
    std::uint8_t byte;
    return read_file(fd, header, 0, 0, &byte, 1);
}
