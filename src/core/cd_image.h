#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace h2::detail
{
    constexpr uint32_t sectorDataSize = 2048;
    constexpr uint32_t rawSectorSize = 2352; // with synchronization, address and error correction
    constexpr uint32_t sectorHeaderSize = 16;

    struct CdFile
    {
        std::string name;
        uint32_t sector = 0;
        uint32_t size = 0;
    };

    // All files in a CD image with raw sectors (MODE1/2352) and an ISO 9660 file system.
    // Throws std::runtime_error if it is something else.
    std::vector<CdFile> listCdImage( const std::filesystem::path & path );

    std::vector<uint8_t> readCdImage( const std::filesystem::path & path, uint64_t sector, uint32_t size );
}
