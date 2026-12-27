#include "map_object.h"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <utility>

#include "artifact.h"
#include "asset_builder.h"
#include "h2core/unit.h"
#include "icn.h"
#include "map_object_info.h"
#include "maps.h"
#include "monster.h"
#include "monster_anim.h"
#include "resource.h"

namespace
{
    using Maps::ObjectGroup;

    struct GroupInfo
    {
        ObjectGroup group;
        const char * title;
        const char * single; // for objects that have no name of their own
    };

    constexpr std::array<GroupInfo, 20> groupInfos = { { { ObjectGroup::ADVENTURE_ARTIFACTS, "Artifacts", "Artifact" },
                                                         { ObjectGroup::ADVENTURE_DWELLINGS, "Dwellings", "Dwelling" },
                                                         { ObjectGroup::ADVENTURE_MINES, "Mines", "Mine" },
                                                         { ObjectGroup::ADVENTURE_POWER_UPS, "Power-ups", "Power-up" },
                                                         { ObjectGroup::ADVENTURE_TREASURES, "Treasures", "Treasure" },
                                                         { ObjectGroup::ADVENTURE_WATER, "Water objects", "Water object" },
                                                         { ObjectGroup::ADVENTURE_MISCELLANEOUS, "Other places", "Place" },
                                                         { ObjectGroup::KINGDOM_TOWNS, "Towns", "Town" },
                                                         { ObjectGroup::KINGDOM_HEROES, "Heroes", "Hero" },
                                                         { ObjectGroup::MONSTERS, "Monsters", "Monster" },
                                                         { ObjectGroup::MAP_EXTRAS, "Boats", "Boat" },
                                                         { ObjectGroup::LANDSCAPE_MOUNTAINS, "Mountains", "Mountain" },
                                                         { ObjectGroup::LANDSCAPE_ROCKS, "Rocks", "Rock" },
                                                         { ObjectGroup::LANDSCAPE_TREES, "Trees", "Tree" },
                                                         { ObjectGroup::LANDSCAPE_WATER, "Lakes and seas", "Water" },
                                                         { ObjectGroup::LANDSCAPE_MISCELLANEOUS, "Other landscape", "Landscape" },
                                                         { ObjectGroup::LANDSCAPE_TOWN_BASEMENTS, "Town basements", "Town basement" },
                                                         { ObjectGroup::LANDSCAPE_FLAGS, "Flags", "Flag" },
                                                         { ObjectGroup::ROADS, "Roads", "Road" },
                                                         { ObjectGroup::STREAMS, "Streams", "Stream" } } };
    static_assert( groupInfos.size() + 1 == static_cast<size_t>( ObjectGroup::GROUP_COUNT ), "Every group but NONE must be listed" );

    const GroupInfo * findGroup( const ObjectGroup group )
    {
        const auto it = std::find_if( groupInfos.begin(), groupInfos.end(), [group]( const GroupInfo & info ) { return info.group == group; } );
        return it == groupInfos.end() ? nullptr : &*it;
    }

    constexpr std::array<const char *, 7> colorNames = { "Blue", "Green", "Red", "Yellow", "Orange", "Purple", "Gray" };

    // In the order the map editor of fheroes2 numbers them.
    std::string raceTitle( const uint32_t race )
    {
        constexpr std::array<const char *, 6> names = { "Knight", "Barbarian", "Sorceress", "Warlock", "Wizard", "Necromancer" };
        return race < names.size() ? names[race] : "Random";
    }

    std::string nameOf( const GroupInfo & info, const Maps::ObjectInfo & object, const size_t index )
    {
        switch ( info.group ) {
        case ObjectGroup::ADVENTURE_ARTIFACTS:
            if ( object.metadata[0] != Artifact::UNKNOWN ) {
                return Artifact( static_cast<int>( object.metadata[0] ) ).GetName();
            }
            break;
        case ObjectGroup::MONSTERS:
            if ( object.objectType == MP2::OBJ_MONSTER ) {
                return Monster( static_cast<int>( object.metadata[0] ) ).GetName();
            }
            break;
        case ObjectGroup::ADVENTURE_MINES:
            if ( object.objectType == MP2::OBJ_MINE ) {
                return Maps::GetMineName( static_cast<int>( object.metadata[0] ) );
            }
            break;
        case ObjectGroup::ADVENTURE_TREASURES:
            if ( object.objectType == MP2::OBJ_RESOURCE ) {
                return Resource::String( static_cast<int>( object.metadata[0] ) );
            }
            break;
        case ObjectGroup::KINGDOM_HEROES:
            return std::string( colorNames.at( object.metadata[0] ) ) + " " + raceTitle( object.metadata[1] );
        case ObjectGroup::KINGDOM_TOWNS:
            return raceTitle( object.metadata[0] ) + ( object.metadata[1] == 1 ? " castle" : " town" );
        case ObjectGroup::LANDSCAPE_FLAGS:
            return std::string( colorNames.at( object.metadata[0] ) ) + ( index % 2 == 0 ? " left flag" : " right flag" );
        case ObjectGroup::LANDSCAPE_TOWN_BASEMENTS:
            return info.single;
        default:
            break;
        }
        return object.objectType == MP2::OBJ_NONE ? info.single : MP2::StringObject( object.objectType );
    }

    h2::Asset convertObject( const GroupInfo & info, const Maps::ObjectInfo & object, const size_t index )
    {
        h2::Asset asset;
        asset.id = h2::detail::makeId( std::string( info.single ) + " " + std::to_string( index ) );
        asset.name = nameOf( info, object, index );

        int left = 0;
        int right = 0;
        int top = 0;
        int bottom = 0;
        const auto extend = [&]( const Maps::ObjectPartInfo & part ) {
            left = std::min( left, part.tileOffset.x );
            right = std::max( right, part.tileOffset.x );
            top = std::min( top, part.tileOffset.y );
            bottom = std::max( bottom, part.tileOffset.y );
        };
        std::for_each( object.groundLevelParts.begin(), object.groundLevelParts.end(), extend );
        std::for_each( object.topLevelParts.begin(), object.topLevelParts.end(), extend );

        h2::Picture picture = h2::detail::objectPicture( object );
        std::vector<std::string> files;
        for ( const h2::PicturePart & part : picture.parts ) {
            if ( std::find( files.begin(), files.end(), part.file ) == files.end() ) {
                files.push_back( part.file );
            }
        }

        asset.properties = { { "Width in tiles", right - left + 1 }, { "Height in tiles", bottom - top + 1 }, { "Sprite files", std::move( files ) } };
        asset.pictures.push_back( std::move( picture ) );
        return asset;
    }

    // Unlike MP2::getIcnIdFromObjectIcnType(), this also knows the files of the expansion before the engine has started.
    int findIcn( const MP2::ObjectIcnType type )
    {
        switch ( type ) {
        case MP2::OBJ_ICN_TYPE_X_LOC1:
            return ICN::X_LOC1;
        case MP2::OBJ_ICN_TYPE_X_LOC2:
            return ICN::X_LOC2;
        case MP2::OBJ_ICN_TYPE_X_LOC3:
            return ICN::X_LOC3;
        default:
            return MP2::getIcnIdFromObjectIcnType( type );
        }
    }

    void addOrigin( h2::Asset & asset, const MP2::MapObjectType type, const h2::detail::Additions additions )
    {
        if ( additions == h2::detail::Additions::None ) {
            return;
        }
        // Artifacts all have the same type, but each is a kind of its own.
        const bool isNewKind = type > MP2::OBJ_RESURRECTION_OBJECT_TYPE || type == MP2::OBJ_ARTIFACT;
        h2::Property origin = h2::detail::someNewImages();
        if ( additions == h2::detail::Additions::All ) {
            origin = isNewKind ? h2::detail::newKind() : h2::detail::newVariant();
        }
        else if ( type == MP2::OBJ_ABANDONED_MINE || type == MP2::OBJ_OBSERVATION_TOWER ) {
            // Variants that reuse some original images. All other objects like that are original ones that were repaired.
            origin = h2::detail::newVariant();
        }
        asset.properties.insert( asset.properties.begin(), std::move( origin ) );
    }

    // Many objects share their name, for example all mountains. Those are numbered.
    void numberSameNames( std::vector<h2::Asset> & assets )
    {
        std::map<std::string, int> counts;
        for ( const h2::Asset & asset : assets ) {
            ++counts[asset.name];
        }
        std::map<std::string, int> numbers;
        for ( h2::Asset & asset : assets ) {
            if ( counts[asset.name] > 1 ) {
                const int number = ++numbers[asset.name];
                asset.name += " " + std::to_string( number );
            }
        }
    }
}

namespace h2::detail
{
    PicturePart objectPart( const MP2::ObjectIcnType icnType, const uint32_t icnIndex, const int x, const int y )
    {
        return { ICN::getIcnFileName( findIcn( icnType ) ), static_cast<int>( icnIndex ), x, y, false, {} };
    }

    std::vector<int> objectAnimation( const MP2::ObjectIcnType icnType, const uint32_t icnIndex )
    {
        std::vector<int> frames;
        if ( const Maps::ObjectPartInfo * info = Maps::getObjectPartByIcn( icnType, icnIndex ) ) {
            for ( int i = 1; i <= info->animationFrames; ++i ) {
                frames.push_back( static_cast<int>( icnIndex ) + i );
            }
        }
        return frames;
    }

    PicturePart heroPart( const uint32_t icnIndex, const int x, const int y )
    {
        return { "MINIHERO.ICN", static_cast<int>( icnIndex ), x, y - 18, false, {} };
    }

    PicturePart monsterPart( const int monsterId, const int x, const int y )
    {
        // Each monster has 9 images: the body, 6 of what moves when it stands, and 2 of attacks.
        const int first = static_cast<int>( Monster( monsterId ).GetSpriteIndex() ) * 9;
        PicturePart part{ "MINIMON.ICN", first, x + 16, y + 30, false, {} };
        for ( const uint8_t frame : fheroes2::getMonsterAnimationSequence() ) {
            part.animation.push_back( first + 1 + frame );
        }
        return part;
    }

    PicturePart boatPart( const uint32_t icnIndex, const int x, const int y )
    {
        // Boats that head to the left are mirrored images of the others, which fheroes2 marks by adding 128.
        const bool mirrored = icnIndex > 128;
        return { "BOAT32.ICN", static_cast<int>( icnIndex % 128 ), mirrored ? x + tileSize + 1 : x, y + tileSize - 11, mirrored, {} };
    }

    PicturePart boatShadowPart( const uint32_t icnIndex, const int x, const int y )
    {
        return { "BOATSHAD.ICN", static_cast<int>( icnIndex % 128 ), x, y + tileSize - 11, false, {} };
    }

    Picture objectPicture( const Maps::ObjectInfo & object )
    {
        Picture picture{ "map", Variant::Fheroes2, {} };

        const Maps::LayeredObjectPartInfo & main = object.groundLevelParts.front();
        switch ( object.objectType ) {
        case MP2::OBJ_HERO:
            picture.parts = { heroPart( main.icnIndex, 0, 0 ) };
            return picture;
        case MP2::OBJ_MONSTER:
            picture.parts = { monsterPart( static_cast<int>( object.metadata[0] ), 0, 0 ) };
            return picture;
        case MP2::OBJ_BOAT:
            picture.parts = { boatShadowPart( main.icnIndex, 0, 0 ), boatPart( main.icnIndex, 0, 0 ) };
            return picture;
        default:
            break;
        }

        const auto add = [&picture]( const Maps::ObjectPartInfo & part ) {
            picture.parts.push_back( objectPart( part.icnType, part.icnIndex, part.tileOffset.x * tileSize, part.tileOffset.y * tileSize ) );
            picture.parts.back().animation = objectAnimation( part.icnType, part.icnIndex );
        };
        for ( const Maps::ObjectLayerType layer : { Maps::TERRAIN_LAYER, Maps::BACKGROUND_LAYER, Maps::SHADOW_LAYER, Maps::OBJECT_LAYER } ) {
            for ( const Maps::LayeredObjectPartInfo & part : object.groundLevelParts ) {
                if ( part.layerType == layer ) {
                    add( part );
                }
            }
        }
        for ( const Maps::ObjectPartInfo & part : object.topLevelParts ) {
            add( part );
        }
        return picture;
    }

    std::string groupTitle( const ObjectGroup group )
    {
        const GroupInfo * info = findGroup( group );
        return info == nullptr ? std::string{} : info->title;
    }

    std::string objectName( const ObjectGroup group, const size_t index )
    {
        const GroupInfo * info = findGroup( group );
        return info == nullptr ? std::string{} : nameOf( *info, Maps::getObjectsByGroup( group ).at( index ), index );
    }
}

namespace h2
{
    std::vector<AssetGroup> mapObjectCatalog( const GameData & data )
    {
        std::vector<AssetGroup> groups;
        detail::AdditionFinder additions( data );
        for ( const GroupInfo & info : groupInfos ) {
            AssetGroup group{ info.title, {} };
            const std::vector<Maps::ObjectInfo> & objects = Maps::getObjectsByGroup( info.group );
            for ( size_t i = 0; i < objects.size(); ++i ) {
                Asset asset = convertObject( info, objects[i], i );
                if ( detail::hasFiles( data, asset.pictures.front() ) ) {
                    addOrigin( asset, objects[i].objectType, additions.find( asset ) );
                    group.assets.push_back( std::move( asset ) );
                }
            }
            numberSameNames( group.assets );
            groups.push_back( std::move( group ) );
        }
        return groups;
    }
}
