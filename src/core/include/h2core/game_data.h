#pragma once

#include <cstdint>
#include <filesystem>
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
        std::vector<int> frames; // indices into the unit's sprite file
    };

    enum class Variant
    {
        // Exactly what the game files contain.
        Original,
        // With the corrections fheroes2 applies. For some units (Swordsman and Golem families) the frames
        // include extra ones that fheroes2 adds to the sprites, so do not combine these with original sprites.
        Fheroes2
    };

    struct UnitAnimations
    {
        std::vector<Animation> animations; // only those the unit has
        uint32_t moveSpeed = 0;
        uint32_t shootSpeed = 0;
        uint32_t flightSpeed = 0;
    };

    // An installed copy of the game.
    //
    // fheroes2 keeps its state in unsynchronised globals, so use this class from one thread only.
    // Variant::Fheroes2 works with a single game folder per process and throws if it is used with another.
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

        // Reads a file from the first archive that has it. Throws std::runtime_error if none does.
        std::vector<uint8_t> readFile( std::string_view name ) const;

        UnitAnimations unitAnimations( const Unit & unit, Variant variant = Variant::Original ) const;

        // Decodes an original image file: ICN and TIL files hold any number of images, BMP files one.
        // Throws std::runtime_error if the file is missing, damaged, or not an image.
        std::vector<Image> loadImages( std::string_view name ) const;

        // The palette all images use.
        Palette palette() const;

        // Number of frames in an original ICN file.
        uint32_t spriteFrameCount( std::string_view icnName ) const;

    private:
        std::filesystem::path _gameDir;
        std::vector<AggArchive> _archives;
    };
}
