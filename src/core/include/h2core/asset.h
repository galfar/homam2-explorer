#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "h2core/game_data.h"
#include "h2core/image.h"

namespace h2
{
    class SpriteCache;

    // One image of an ICN file as part of a picture.
    struct PicturePart
    {
        std::string file;
        int frame = 0; // -1 if there are only the images of the animation

        // Where the image goes, before its own offset is added.
        int x = 0;
        int y = 0;
        bool mirrored = false;

        // Images drawn on top of the first one, one per animation step. Empty if this part does not move.
        std::vector<int> animation = {};
    };

    struct Picture
    {
        std::string name; // for example "icon"
        Variant variant = Variant::Original; // which version of the ICN files the parts come from
        std::vector<PicturePart> parts; // in drawing order
    };

    // Time between two animation steps in the game.
    constexpr int animationStepMs = 250;

    // Number of steps until the animation repeats, 1 if nothing moves.
    int stepCount( const Picture & picture );

    // Draws all parts. The result is as large as the parts need, its offset is relative to the origin of the parts.
    // Throws std::runtime_error if a file or a frame is missing.
    Image compose( const Picture & picture, SpriteCache & sprites, int step = 0 );

    struct Property
    {
        std::string name; // English, for example "Spell points"
        std::variant<int, std::string, std::vector<std::string>> value;
    };

    // Something described by a few properties and pictures: a spell, an artifact or an object of the adventure map.
    struct Asset
    {
        std::string id; // for example "chain-lightning", unique among all of them and also not used by any unit
        std::string name;
        std::string description; // may be empty
        std::vector<Property> properties;
        std::vector<Picture> pictures; // never empty, the first one is the most important
    };

    struct AssetGroup
    {
        std::string title;
        std::vector<Asset> assets;
    };

    // Texts and values come from the fheroes2 tables. Assets whose pictures need files of the expansion
    // are left out if 'data' does not have it.
    std::vector<AssetGroup> spellCatalog( const GameData & data );
    std::vector<AssetGroup> artifactCatalog( const GameData & data );

    // All objects known to the map editor of fheroes2. Their pictures use Variant::Fheroes2.
    std::vector<AssetGroup> mapObjectCatalog( const GameData & data );

    // Finds an asset by ID or name, ignoring case. Returns nullptr if there is none.
    const Asset * findAsset( const std::vector<AssetGroup> & catalog, std::string_view idOrName );
}
