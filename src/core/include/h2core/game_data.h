#pragma once

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "h2core/agg_archive.h"
#include "h2core/image.h"
#include "h2core/unit.h"

namespace h2
{
    struct Animation
    {
        std::string name; // for example "death"
        std::vector<int> frames; // indices into the unit's sprites

        // Only for movement, otherwise empty: how far the unit has walked in each frame, in pixels.
        // It is part of the image offsets, so subtract it from them to show the unit walking on the spot.
        std::vector<int> shiftX;
    };

    inline bool operator==( const Animation & a, const Animation & b )
    {
        return a.name == b.name && a.frames == b.frames && a.shiftX == b.shiftX;
    }

    enum class Variant
    {
        // Exactly what the game files contain.
        Original,
        // With the corrections fheroes2 applies. For some units (Swordsman and Golem families) the animations
        // use extra frames that fheroes2 adds to the sprites, so always load both as the same variant.
        Fheroes2
    };

    // The file with fheroes2's own images is missing or has the wrong version, so there is no Variant::Fheroes2.
    class ArtworkError : public std::runtime_error
    {
    public:
        // The message begins with 'consequence', what does not work because of the problem.
        explicit ArtworkError( const std::string & problem, const std::string & consequence = {} )
            : std::runtime_error( consequence + problem )
            , _problem( problem )
        {}

        // The same for everything that does not work.
        const std::string & problem() const
        {
            return _problem;
        }

    private:
        std::string _problem;
    };

    // Throws ArtworkError if the file is missing. Its contents are only checked when it is used.
    void checkArtwork();

    struct UnitAnimations
    {
        std::vector<Animation> animations; // only those the unit has
        uint32_t moveSpeed = 0; // milliseconds to move by one tile
        uint32_t shootSpeed = 0; // milliseconds until the shot leaves
        uint32_t flightSpeed = 0; // pixels per flight cycle
    };

    // Uncompressed sound. Samples are unsigned if they have 8 bits, or signed and little-endian if they have 16.
    struct Sound
    {
        uint32_t sampleRate = 0;
        std::vector<uint8_t> samples;
        int channels = 1;
        int bitsPerSample = 8;

        // Bytes for one sample of all channels.
        size_t blockSize() const
        {
            return static_cast<size_t>( channels ) * static_cast<size_t>( bitsPerSample ) / 8;
        }

        double seconds() const
        {
            return sampleRate == 0 ? 0 : static_cast<double>( samples.size() / blockSize() ) / sampleRate;
        }
    };

    // An installed copy of the game.
    //
    // fheroes2 keeps its state in unsynchronised globals, so use this class from one thread at a time only.
    // Variant::Fheroes2 works with a single game folder per process and throws if it is used with another.
    // It also needs fheroes2's own file files/data/resurrection.h2d next to the program and throws ArtworkError without it.
    class GameData
    {
    public:
        // 'gameDir' is the folder that contains DATA. Throws std::runtime_error if it is unusable.
        explicit GameData( const std::filesystem::path & gameDir );

        const std::filesystem::path & gameDir() const
        {
            return _gameDir;
        }

        bool hasPriceOfLoyalty() const
        {
            return _archives.size() > 1;
        }

        // In lookup order: the expansion archive, if there is one, overrides the main archive.
        const std::vector<AggArchive> & archives() const
        {
            return _archives;
        }

        bool hasFile( std::string_view name ) const;

        // Reads a file from the first archive that has it. Throws std::runtime_error if none does.
        // Can be limited to the beginning of the file.
        std::vector<uint8_t> readFile( std::string_view name, uint32_t maxSize = UINT32_MAX ) const;

        UnitAnimations unitAnimations( const Unit & unit, Variant variant = Variant::Original ) const;

        // The images that the frames of unitAnimations() refer to.
        std::vector<Image> unitSprites( const Unit & unit, Variant variant = Variant::Original ) const;

        // Reads an 82M file. Throws std::runtime_error if it is missing.
        Sound loadSound( std::string_view name ) const;

        // Decodes an image file: ICN and TIL files hold any number of images, BMP files one.
        // Variant::Fheroes2 works with ICN files only. Some get images that the original file does not have.
        // Throws std::runtime_error if the file is missing, damaged, or not an image.
        std::vector<Image> loadImages( std::string_view name, Variant variant = Variant::Original ) const;

        // The palette all images use.
        Palette palette() const;

        // Number of frames in an original ICN file.
        uint32_t spriteFrameCount( std::string_view icnName ) const;

    private:
        std::filesystem::path _gameDir;
        std::vector<AggArchive> _archives;
    };
}
