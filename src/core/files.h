#pragma once

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace h2::detail
{
    // Finds a file or folder ignoring case, because the original files use upper case names, which matters on
    // case-sensitive file systems. Returns an empty path if there is none.
    std::filesystem::path findChild( const std::filesystem::path & dir, std::string_view name );

    // The folder with the files that come with this program.
    std::filesystem::path programDir();

    // Reads a file, or only a part of it. Throws std::runtime_error if that fails.
    std::vector<uint8_t> readBytes( const std::filesystem::path & path, size_t maxSize = SIZE_MAX, uint64_t offset = 0 );
}
