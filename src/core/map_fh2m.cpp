// Reads the map format of fheroes2.

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "artifact.h"
#include "map_format_info.h"
#include "map_object.h"
#include "map_object_info.h"
#include "map_tiles.h"
#include "maps_fileinfo.h"
#include "monster.h"
#include "rand.h"
#include "serialize.h"

namespace
{
    using namespace h2;
    using namespace h2::detail;
    using Maps::ObjectGroup;
    using Maps::Map_Format::MapFormat;

    struct PlacedObject
    {
        uint32_t uid;
        ObjectGroup group;
        size_t index;
        int x;
        int y;
    };

    template <typename Metadata>
    const Metadata * find( const std::map<uint32_t, Metadata> & all, const uint32_t uid )
    {
        const auto it = all.find( uid );
        return it == all.end() ? nullptr : &it->second;
    }

    std::vector<std::string> describeFunds( const Funds & funds )
    {
        return describeResources( funds.wood, funds.mercury, funds.ore, funds.sulfur, funds.crystal, funds.gems, funds.gold );
    }

    std::string artifactName( const int id )
    {
        const Artifact artifact( id );
        return id > Artifact::UNKNOWN && artifact.isValid() ? artifact.GetName() : std::string{};
    }

    template <typename Types, typename Counts>
    std::vector<std::string> describeArmy( const Types & types, const Counts & counts )
    {
        std::vector<std::string> army;
        for ( size_t i = 0; i < types.size(); ++i ) {
            army.push_back( describeTroop( types[i], counts[i] ) );
        }
        return army;
    }

    int colorIndex( const int colorBit )
    {
        for ( int i = 0; i < colorCount; ++i ) {
            if ( colorBit == 1 << i ) {
                return i;
            }
        }
        return colorCount;
    }

    MapRules readRules( const MapFormat & format )
    {
        MapRules rules;
        rules.format = "fheroes2";
        rules.difficulty = format.difficulty;
        rules.colors = format.availablePlayerColors;
        rules.humanColors = format.humanPlayerColors;
        rules.computerColors = format.computerPlayerColors;
        std::copy( format.playerRace.begin(), format.playerRace.end(), rules.races.begin() );

        const auto first = []( const std::vector<uint32_t> & values ) { return values.empty() ? 0 : static_cast<int>( values.front() ); };
        const int victoryValue = first( format.victoryConditionMetadata );
        rules.victory = format.victoryConditionType;
        rules.computerCanWinToo = format.isVictoryConditionApplicableForAI;
        rules.allowsNormalVictory = format.allowNormalVictory;
        rules.victoryX = victoryValue % format.width;
        rules.victoryY = victoryValue / format.width;
        rules.victoryValue = victoryValue;
        rules.alliedColors = format.alliances.empty() ? 0 : format.alliances.front();

        const int lossValue = first( format.lossConditionMetadata );
        rules.loss = format.lossConditionType;
        rules.lossX = lossValue % format.width;
        rules.lossY = lossValue / format.width;
        rules.lossDays = lossValue;
        return rules;
    }

    // Adds the parts of an object to the tiles that it covers.
    void placeObject( MapTiles & tiles, const PlacedObject & placed, const Maps::ObjectInfo & object )
    {
        if ( object.objectType == MP2::OBJ_MONSTER ) {
            const uint32_t sprite = Monster( static_cast<int>( object.metadata[0] ) ).GetSpriteIndex();
            tiles.at( placed.x, placed.y ).ground.push_back( { placed.uid, MP2::OBJ_ICN_TYPE_MONS32, static_cast<uint8_t>( sprite ), Maps::OBJECT_LAYER } );
            return;
        }
        for ( const Maps::LayeredObjectPartInfo & part : object.groundLevelParts ) {
            const int x = placed.x + part.tileOffset.x;
            const int y = placed.y + part.tileOffset.y;
            if ( tiles.contains( x, y ) ) {
                tiles.at( x, y ).ground.push_back( { placed.uid, part.icnType, static_cast<uint8_t>( part.icnIndex ), part.layerType } );
            }
        }
        for ( const Maps::ObjectPartInfo & part : object.topLevelParts ) {
            const int x = placed.x + part.tileOffset.x;
            const int y = placed.y + part.tileOffset.y;
            if ( tiles.contains( x, y ) ) {
                tiles.at( x, y ).top.push_back( { placed.uid, part.icnType, static_cast<uint8_t>( part.icnIndex ), Maps::OBJECT_LAYER } );
            }
        }
    }

    // Unlike those of towns, the flags of other places are not stored as objects.
    void placeFlags( MapTiles & tiles, const PlacedObject & placed, const MP2::MapObjectType type, const int color )
    {
        const auto add = [&]( const int offsetX, const int offsetY, const int icnIndex, const bool onTop ) {
            const int x = placed.x + offsetX;
            const int y = placed.y + offsetY;
            if ( tiles.contains( x, y ) ) {
                MapTile & tile = tiles.at( x, y );
                ( onTop ? tile.top : tile.ground )
                    .push_back( { placed.uid, MP2::OBJ_ICN_TYPE_FLAG32, static_cast<uint8_t>( icnIndex + color ), Maps::OBJECT_LAYER } );
            }
        };
        switch ( type ) {
        case MP2::OBJ_MINE:
            add( 0, 0, 14, true );
            break;
        case MP2::OBJ_ALCHEMIST_LAB:
            add( 0, -1, 21, true );
            break;
        case MP2::OBJ_SAWMILL:
            add( 1, -1, 28, true );
            break;
        case MP2::OBJ_LIGHTHOUSE:
            add( -1, 0, 49, false );
            add( 0, 0, 56, false );
            break;
        default:
            break;
        }
    }

    MapObject makeObject( const PlacedObject & placed, const MP2::MapObjectType type, const MapFormat & format, const MapTiles & tiles )
    {
        MapObject object;
        object.group = groupTitle( placed.group );
        object.name = objectName( placed.group, placed.index );
        object.x = placed.x;
        object.y = placed.y;

        const auto owner = tiles.owners.find( placed.uid );
        const std::string ownerName = colorName( owner == tiles.owners.end() ? colorCount : owner->second );

        if ( placed.group == ObjectGroup::KINGDOM_TOWNS ) {
            const auto * town = find( format.castleMetadata, placed.uid );
            addText( object.properties, "Name", town == nullptr ? std::string{} : toUtf8( town->customName ) );
            object.properties.push_back( { "Owner", ownerName } );
            if ( town != nullptr ) {
                addList( object.properties, "Army", describeArmy( town->defenderMonsterType, town->defenderMonsterCount ) );
            }
        }
        else if ( owner != tiles.owners.end() ) {
            object.properties.push_back( { "Owner", ownerName } );
        }

        // Prisoners are heroes too.
        if ( placed.group == ObjectGroup::KINGDOM_HEROES || type == MP2::OBJ_JAIL ) {
            if ( const auto * hero = find( format.heroMetadata, placed.uid ) ) {
                addText( object.properties, "Name", toUtf8( hero->customName ) );
                addList( object.properties, "Army", describeArmy( hero->armyMonsterType, hero->armyMonsterCount ) );
                if ( hero->customExperience > 0 ) {
                    object.properties.push_back( { "Experience", hero->customExperience } );
                }
                std::vector<std::string> artifacts;
                for ( const int id : hero->artifact ) {
                    artifacts.push_back( artifactName( id ) );
                }
                addList( object.properties, "Artifacts", std::move( artifacts ) );
            }
        }
        if ( const auto * monster = find( format.monsterMetadata, placed.uid ); monster != nullptr && monster->count > 0 ) {
            object.properties.push_back( { "Count", monster->count } );
        }
        if ( const auto * value = find( format.valueMetadata, placed.uid ); value != nullptr && value->count > 0 ) {
            object.properties.push_back( { type == MP2::OBJ_ABYSS ? "Radius" : "Count", value->count } );
        }
        if ( const auto * sign = find( format.signMetadata, placed.uid ) ) {
            addText( object.properties, "Text", toUtf8( sign->message ) );
        }
        if ( const auto * event = find( format.adventureMapEventMetadata, placed.uid ) ) {
            addText( object.properties, "Text", toUtf8( event->message ) );
            addList( object.properties, "Resources", describeFunds( event->resources ) );
            addText( object.properties, "Artifact", artifactName( event->artifact ) );
            addText( object.properties, "Monsters", describeTroop( event->monsterType, event->monsterCount ) );
        }
        if ( const auto * sphinx = find( format.sphinxMetadata, placed.uid ) ) {
            addText( object.properties, "Question", toUtf8( sphinx->riddle ) );
            std::vector<std::string> answers;
            for ( const std::string & answer : sphinx->answers ) {
                answers.push_back( toUtf8( answer ) );
            }
            addList( object.properties, "Answers", std::move( answers ) );
            addList( object.properties, "Resources", describeFunds( sphinx->resources ) );
            addText( object.properties, "Artifact", artifactName( sphinx->artifact ) );
        }
        return object;
    }
}

namespace
{
    // fheroes2 does not tell which version of the format it supports, but writes it at the start of each map.
    int supportedVersion()
    {
        static const int version = []() {
            RWStreamBuf stream;
            stream.setBigendian( true );
            Maps::Map_Format::saveMap( stream, MapFormat{} );
            return static_cast<int>( stream.get16() );
        }();
        return version;
    }
}

namespace h2::detail
{
    Map loadFh2m( const std::vector<uint8_t> & bytes )
    {
        // fheroes2 checks these itself if it opens the file, but its functions do not support all paths on Windows.
        constexpr std::array<uint8_t, 6> magic = { 'h', '2', 'm', 'a', 'p', 0 };
        if ( bytes.size() < magic.size() || !std::equal( magic.begin(), magic.end(), bytes.begin() ) ) {
            throw std::runtime_error( "not a map" );
        }
        ROStreamBuf stream( bytes );
        stream.setBigendian( true );
        stream.skip( magic.size() );

        ROStreamBuf versionStream( bytes );
        versionStream.setBigendian( true );
        versionStream.skip( magic.size() );
        if ( const int version = versionStream.get16(); version > supportedVersion() ) {
            throw UnsupportedMapVersion( "made by a newer version of fheroes2. The map has format version " + std::to_string( version )
                                         + ", this program supports versions up to " + std::to_string( supportedVersion() ) );
        }

        // Loading maps of older versions chooses between two images for some roads. It must always be the same one.
        Rand::CurrentThreadRandomDevice() = Rand::PCG32( 1 );

        MapFormat format;
        if ( !Maps::Map_Format::loadMap( stream, format ) || format.width <= 0
             || format.tiles.size() != static_cast<size_t>( format.width ) * static_cast<size_t>( format.width ) ) {
            throw std::runtime_error( "damaged" );
        }

        Map map;
        map.name = toUtf8( format.name );
        map.description = toUtf8( format.description );
        map.size = format.width;
        map.properties = describeRules( readRules( format ), map.size );
        addText( map.properties, "Notes of the author", toUtf8( format.creatorNotes ) );
        std::vector<std::string> events;
        for ( const auto & event : format.dailyEvents ) {
            std::string text = describeEventDay( static_cast<int>( event.firstOccurrenceDay ), static_cast<int>( event.repeatPeriodInDays ) );
            for ( const std::string & resource : describeFunds( event.resources ) ) {
                text += ", " + resource;
            }
            events.push_back( text + ( event.message.empty() ? "" : ": " + toUtf8( event.message ) ) );
        }
        addList( map.properties, "Timed events", std::move( events ) );
        std::vector<std::string> rumors;
        for ( const std::string & rumor : format.rumors ) {
            rumors.push_back( toUtf8( rumor ) );
        }
        addList( map.properties, "Rumors", std::move( rumors ) );

        auto tiles = std::make_shared<MapTiles>();
        tiles->size = map.size;
        tiles->tiles.resize( format.tiles.size() );
        std::vector<PlacedObject> placed;
        for ( size_t i = 0; i < format.tiles.size(); ++i ) {
            tiles->tiles[i].terrainIndex = format.tiles[i].terrainIndex;
            tiles->tiles[i].terrainFlags = format.tiles[i].terrainFlags;
            for ( const auto & object : format.tiles[i].objects ) {
                if ( object.group <= ObjectGroup::NONE || object.group >= ObjectGroup::GROUP_COUNT
                     || object.index >= Maps::getObjectsByGroup( object.group ).size() ) {
                    throw std::runtime_error( "contains an unknown object" );
                }
                placed.push_back( { object.id, object.group, object.index, static_cast<int>( i ) % map.size, static_cast<int>( i ) / map.size } );
                if ( object.group == ObjectGroup::LANDSCAPE_FLAGS ) {
                    tiles->owners[object.id] = static_cast<int>( Maps::getObjectInfo( object.group, static_cast<int32_t>( object.index ) ).metadata[0] );
                }
            }
        }
        for ( const auto & [uid, metadata] : format.capturableObjectsMetadata ) {
            tiles->owners[uid] = colorIndex( static_cast<int>( metadata.ownerColor ) );
        }
        // Neutral places are left out.
        for ( auto it = tiles->owners.begin(); it != tiles->owners.end(); ) {
            it = it->second >= colorCount ? tiles->owners.erase( it ) : std::next( it );
        }

        for ( const PlacedObject & object : placed ) {
            const MP2::MapObjectType type = Maps::getObjectsByGroup( object.group )[object.index].objectType;
            if ( MP2::isOffGameActionObject( type ) ) {
                map.objects.push_back( makeObject( object, type, format, *tiles ) );
                map.objects.back().uid = object.uid;
            }
            if ( type == MP2::OBJ_ABANDONED_MINE ) {
                tiles->hauntedTiles.push_back( static_cast<size_t>( object.y ) * static_cast<size_t>( map.size ) + static_cast<size_t>( object.x ) );
            }
        }

        // Objects with a higher number are newer and go on top.
        std::stable_sort( placed.begin(), placed.end(), []( const PlacedObject & a, const PlacedObject & b ) { return a.uid < b.uid; } );
        for ( const PlacedObject & object : placed ) {
            placeObject( *tiles, object, Maps::getObjectsByGroup( object.group )[object.index] );
        }
        for ( const PlacedObject & object : placed ) {
            if ( const auto owner = tiles->owners.find( object.uid ); owner != tiles->owners.end() ) {
                placeFlags( *tiles, object, Maps::getObjectsByGroup( object.group )[object.index].objectType, owner->second );
            }
        }
        std::for_each( tiles->tiles.begin(), tiles->tiles.end(), sortParts );

        map.tiles = std::move( tiles );
        return map;
    }
}
