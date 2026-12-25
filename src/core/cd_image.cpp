#include "cd_image.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <set>
#include <stdexcept>

namespace
{
    uint32_t readLE32( const std::vector<uint8_t> & bytes, const size_t offset )
    {
        return bytes.at( offset ) | static_cast<uint32_t>( bytes.at( offset + 1 ) ) << 8 | static_cast<uint32_t>( bytes.at( offset + 2 ) ) << 16
               | static_cast<uint32_t>( bytes.at( offset + 3 ) ) << 24;
    }
}

namespace h2::detail
{
    std::vector<uint8_t> readCdImage( const std::filesystem::path & path, const uint64_t sector, const uint32_t size )
    {
        // Damaged sizes must not make us reserve gigabytes.
        std::error_code ec;
        const uint64_t sectorCount = std::filesystem::file_size( path, ec ) / rawSectorSize;
        const uint64_t needed = ( static_cast<uint64_t>( size ) + sectorDataSize - 1 ) / sectorDataSize;
        if ( ec || sector > sectorCount || needed > sectorCount - sector ) {
            throw std::runtime_error( path.filename().u8string() + ": the CD image is damaged" );
        }

        std::ifstream file( path, std::ios::binary );
        file.seekg( static_cast<std::streamoff>( sector * rawSectorSize ) );
        std::vector<char> raw( static_cast<size_t>( needed ) * rawSectorSize );
        file.read( raw.data(), static_cast<std::streamsize>( raw.size() ) );
        if ( !file ) {
            throw std::runtime_error( path.filename().u8string() + ": cannot read the CD image" );
        }

        std::vector<uint8_t> bytes;
        bytes.reserve( static_cast<size_t>( needed ) * sectorDataSize );
        for ( size_t start = 0; start < raw.size(); start += rawSectorSize ) {
            const auto data = raw.begin() + static_cast<std::ptrdiff_t>( start + sectorHeaderSize );
            bytes.insert( bytes.end(), data, data + sectorDataSize );
        }
        bytes.resize( size );
        return bytes;
    }

    std::vector<CdFile> listCdImage( const std::filesystem::path & path )
    {
        constexpr uint64_t volumeDescriptorSector = 16;
        constexpr size_t rootRecord = 156;
        constexpr std::string_view signature = "CD001";

        const std::vector<uint8_t> volume = readCdImage( path, volumeDescriptorSector, sectorDataSize );
        if ( volume[0] != 1 || !std::equal( signature.begin(), signature.end(), volume.begin() + 1 ) ) {
            throw std::runtime_error( path.filename().u8string() + ": not a supported CD image" );
        }

        std::vector<CdFile> files;
        std::set<uint32_t> visited;
        const std::function<void( uint32_t, uint32_t )> list = [&]( const uint32_t sector, const uint32_t size ) {
            if ( !visited.insert( sector ).second ) {
                return;
            }
            const std::vector<uint8_t> folder = readCdImage( path, sector, size );
            for ( size_t start = 0; start < folder.size(); ) {
                const size_t length = folder[start];
                if ( length == 0 ) {
                    // Entries do not cross sectors.
                    start = ( start / sectorDataSize + 1 ) * sectorDataSize;
                    continue;
                }
                constexpr size_t nameStart = 33;
                if ( length <= nameStart || start + length > folder.size() || nameStart + folder[start + 32] > length ) {
                    throw std::runtime_error( path.filename().u8string() + ": the CD image is damaged" );
                }
                const uint32_t entrySector = readLE32( folder, start + 2 );
                const uint32_t entrySize = readLE32( folder, start + 10 );
                const auto name = folder.begin() + static_cast<std::ptrdiff_t>( start + nameStart );
                std::string text( name, name + folder[start + 32] );
                const bool isFolder = ( folder[start + 25] & 2 ) != 0;
                start += length;

                if ( isFolder ) {
                    // The first two entries are the folder itself and its parent.
                    if ( text.size() != 1 || text[0] > 1 ) {
                        list( entrySector, entrySize );
                    }
                }
                else {
                    // Names can end with a version, as in "INTRO.SMK;1".
                    files.push_back( { text.substr( 0, text.find( ';' ) ), entrySector, entrySize } );
                }
            }
        };
        list( readLE32( volume, rootRecord + 2 ), readLE32( volume, rootRecord + 10 ) );
        return files;
    }
}
