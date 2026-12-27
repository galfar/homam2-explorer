#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace h2
{
    struct ArchiveEntry
    {
        std::string name;
        uint32_t offset = 0;
        uint32_t size = 0;
    };

    // Index of an AGG archive. fheroes2 has its own reader, but it cannot list what is inside.
    class AggArchive
    {
    public:
        // Throws std::runtime_error if the file is missing or damaged.
        explicit AggArchive( std::filesystem::path path );

        const std::filesystem::path & path() const
        {
            return _path;
        }

        // Sorted by name.
        const std::vector<ArchiveEntry> & entries() const
        {
            return _entries;
        }

        // Ignores case. Returns nullptr if there is no such entry.
        const ArchiveEntry * find( std::string_view name ) const;

        // Reads a file, or only its beginning.
        std::vector<uint8_t> read( const ArchiveEntry & entry, uint32_t maxSize = UINT32_MAX ) const;

    private:
        std::filesystem::path _path;
        std::vector<ArchiveEntry> _entries;
    };
}
