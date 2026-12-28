// Reads the map formats of the original game: MP2 and H2C, and MX2 and HXC of its expansion.

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "artifact.h"
#include "map_object.h"
#include "map_object_info.h"
#include "map_tiles.h"
#include "maps.h"
#include "maps_fileinfo.h"
#include "monster.h"
#include "race.h"
#include "resource.h"

namespace
{
    using namespace h2;
    using namespace h2::detail;

    class Reader
    {
    public:
        explicit Reader( const std::vector<uint8_t> & bytes )
            : _bytes( bytes )
        {}

        void seek( const size_t position )
        {
            _position = position;
        }

        void skip( const size_t count )
        {
            _position += count;
        }

        size_t position() const
        {
            return _position;
        }

        int u8()
        {
            if ( _position >= _bytes.size() ) {
                throw std::runtime_error( "the file ends too early" );
            }
            return _bytes[_position++];
        }

        int u16()
        {
            const int low = u8();
            return low | u8() << 8;
        }

        uint32_t u32()
        {
            const auto low = static_cast<uint32_t>( u16() );
            return low | static_cast<uint32_t>( u16() ) << 16;
        }

        int s32()
        {
            return static_cast<int>( u32() );
        }

        // Up to 'size' bytes, a zero byte ends the text earlier. Continues after all of them.
        std::string text( const size_t size )
        {
            const size_t begin = std::min( _position, _bytes.size() );
            const size_t end = std::min( size, _bytes.size() - begin ) + begin;
            const auto first = _bytes.begin() + static_cast<std::ptrdiff_t>( begin );
            const auto last = _bytes.begin() + static_cast<std::ptrdiff_t>( end );
            _position = end;
            return toUtf8( std::string( first, std::find( first, last, uint8_t{ 0 } ) ) );
        }

        std::string remainingText()
        {
            return text( _bytes.size() );
        }

    private:
        const std::vector<uint8_t> & _bytes;
        size_t _position = 0;
    };

    // What is known about a tile besides the pictures on it.
    struct TileInfo
    {
        MP2::MapObjectType type = MP2::OBJ_NONE;
        int value = 0; // depends on the type: the number of monsters, or the number of the block with further data
    };

    struct ObjectKind
    {
        Maps::ObjectGroup group = Maps::ObjectGroup::NONE;
        size_t index = 0;
    };

    // Finds out from the picture which object of the fheroes2 tables stands on a tile.
    ObjectKind findKind( const MapPart & part, const MP2::MapObjectType type )
    {
        static const std::map<std::pair<int, int>, std::vector<ObjectKind>> kinds = []() {
            std::map<std::pair<int, int>, std::vector<ObjectKind>> result;
            for ( int i = 1; i < static_cast<int>( Maps::ObjectGroup::GROUP_COUNT ); ++i ) {
                const auto group = static_cast<Maps::ObjectGroup>( i );
                const std::vector<Maps::ObjectInfo> & objects = Maps::getObjectsByGroup( group );
                for ( size_t index = 0; index < objects.size(); ++index ) {
                    const Maps::LayeredObjectPartInfo & main = objects[index].groundLevelParts.front();
                    result[{ static_cast<int>( main.icnType ), static_cast<int>( main.icnIndex ) }].push_back( { group, index } );
                }
            }
            return result;
        }();

        if ( const auto it = kinds.find( { static_cast<int>( part.icnType ), part.icnIndex } ); it != kinds.end() ) {
            for ( const ObjectKind & kind : it->second ) {
                if ( Maps::getObjectsByGroup( kind.group )[kind.index].objectType == type ) {
                    return kind;
                }
            }
        }
        return {};
    }

    MapPart makePart( const uint32_t uid, const int icnType, const int icnIndex, const int layer )
    {
        return { uid, static_cast<MP2::ObjectIcnType>( icnType ), static_cast<uint8_t>( icnIndex ), static_cast<Maps::ObjectLayerType>( layer & 3 ) };
    }

    std::vector<std::string> readArmy( Reader & reader )
    {
        std::vector<int> types;
        for ( int i = 0; i < 5; ++i ) {
            types.push_back( reader.u8() + 1 );
        }
        std::vector<std::string> army;
        for ( const int type : types ) {
            army.push_back( describeTroop( type, reader.u16() ) );
        }
        return army;
    }

    std::vector<std::string> readResources( Reader & reader )
    {
        const int wood = reader.s32();
        const int mercury = reader.s32();
        const int ore = reader.s32();
        const int sulfur = reader.s32();
        const int crystal = reader.s32();
        const int gems = reader.s32();
        const int gold = reader.s32();
        return describeResources( wood, mercury, ore, sulfur, crystal, gems, gold );
    }

    std::string readArtifact( Reader & reader )
    {
        const Artifact artifact( ( reader.u16() + 1 ) & 0xFFFF );
        return artifact.isValid() ? artifact.GetName() : std::string{};
    }

    void readTown( Reader & reader, MapObject & object, int & owner )
    {
        owner = reader.u8();
        reader.seek( 7 );
        const bool hasArmy = reader.u8() != 0;
        std::vector<std::string> army = readArmy( reader );
        reader.seek( 24 );
        const bool hasName = reader.u8() != 0;
        addText( object.properties, "Name", hasName ? reader.text( 13 ) : std::string{} );
        object.properties.push_back( { "Owner", colorName( owner ) } );
        if ( hasArmy ) {
            addList( object.properties, "Army", std::move( army ) );
        }
    }

    void readHero( Reader & reader, MapObject & object )
    {
        reader.seek( 1 );
        const bool hasArmy = reader.u8() != 0;
        std::vector<std::string> army = readArmy( reader );
        reader.seek( 23 );
        const int experience = reader.s32();
        reader.seek( 45 );
        const bool hasName = reader.u8() != 0;
        addText( object.properties, "Name", hasName ? reader.text( 13 ) : std::string{} );
        if ( hasArmy ) {
            addList( object.properties, "Army", std::move( army ) );
        }
        if ( experience > 0 ) {
            object.properties.push_back( { "Experience", experience } );
        }
    }

    void readEvent( Reader & reader, MapObject & object )
    {
        reader.seek( 1 );
        std::vector<std::string> resources = readResources( reader );
        std::string artifact = readArtifact( reader );
        reader.seek( 49 );
        addText( object.properties, "Text", reader.remainingText() );
        addList( object.properties, "Resources", std::move( resources ) );
        addText( object.properties, "Artifact", std::move( artifact ) );
    }

    void readSphinx( Reader & reader, MapObject & object )
    {
        reader.seek( 1 );
        std::vector<std::string> resources = readResources( reader );
        std::string artifact = readArtifact( reader );
        const int answerCount = reader.u8();
        std::vector<std::string> answers;
        for ( int i = 0; i < 8; ++i ) {
            std::string answer = reader.text( 13 );
            if ( i < answerCount ) {
                answers.push_back( std::move( answer ) );
            }
        }
        addText( object.properties, "Question", reader.remainingText() );
        addList( object.properties, "Answers", std::move( answers ) );
        addList( object.properties, "Resources", std::move( resources ) );
        addText( object.properties, "Artifact", std::move( artifact ) );
    }

    int readColors( Reader & reader )
    {
        int colors = 0;
        for ( int i = 0; i < colorCount; ++i ) {
            colors |= ( reader.u8() != 0 ? 1 : 0 ) << i;
        }
        return colors;
    }

    MapRules readRules( const std::vector<uint8_t> & bytes, const bool isExpansion )
    {
        Reader reader( bytes );
        MapRules rules;
        rules.format = isExpansion ? "The Price of Loyalty" : "The Succession Wars";
        reader.seek( 4 );
        rules.difficulty = reader.u16();
        reader.skip( 2 );
        rules.colors = readColors( reader );
        rules.humanColors = readColors( reader );
        rules.computerColors = readColors( reader );

        reader.seek( 29 );
        rules.victory = reader.u8();
        rules.computerCanWinToo = reader.u8() != 0;
        rules.allowsNormalVictory = reader.u8() != 0;
        const int victoryValue = reader.u16();
        rules.loss = reader.u8();
        const int lossValue = reader.u16();
        reader.skip( 1 );
        for ( int & race : rules.races ) {
            race = ::Race::IndexToRace( reader.u8() );
        }

        // Two numbers whose meaning depends on the conditions.
        rules.victoryX = victoryValue;
        rules.victoryY = reader.u16();
        rules.lossX = lossValue;
        rules.lossY = reader.u16();
        rules.lossDays = lossValue;
        rules.victoryValue = rules.victory == Maps::FileInfo::VICTORY_COLLECT_ENOUGH_GOLD ? victoryValue * 1000 : victoryValue;

        // The first players are on one side, the rest on the other.
        int left = victoryValue;
        for ( int i = 0; i < colorCount && left > 0; ++i ) {
            if ( ( rules.colors >> i & 1 ) != 0 ) {
                rules.alliedColors |= 1 << i;
                --left;
            }
        }
        return rules;
    }

    MP2::MapObjectType correctType( const int type, const MapTile & tile )
    {
        switch ( type ) {
        // Thatched huts, which fheroes2 treats like peasant huts.
        case 65:
            return MP2::OBJ_NON_ACTION_PEASANT_HUT;
        case 193:
            return MP2::OBJ_PEASANT_HUT;
        // The expansion uses the same number for several objects, only their pictures tell which one it is.
        case MP2::OBJ_EXPANSION_DWELLING:
        case MP2::OBJ_EXPANSION_OBJECT:
            for ( const std::vector<MapPart> * parts : { &tile.ground, &tile.top } ) {
                for ( const MapPart & part : *parts ) {
                    const MP2::MapObjectType found = Maps::getObjectTypeByIcn( part.icnType, part.icnIndex );
                    if ( MP2::isOffGameActionObject( found ) ) {
                        return found;
                    }
                }
            }
            break;
        default:
            break;
        }
        return static_cast<MP2::MapObjectType>( type );
    }

    MapObject makeObject( const MapTile & tile, const TileInfo & info )
    {
        MapObject object;
        ObjectKind kind;
        for ( const MapPart & part : tile.ground ) {
            kind = info.type == MP2::OBJ_MONSTER ? ObjectKind{} : findKind( part, info.type );
            if ( kind.group != Maps::ObjectGroup::NONE ) {
                break;
            }
        }
        object.group = groupTitle( kind.group == Maps::ObjectGroup::NONE ? Maps::ObjectGroup::ADVENTURE_MISCELLANEOUS : kind.group );
        object.name = kind.group == Maps::ObjectGroup::NONE ? MP2::StringObject( info.type ) : objectName( kind.group, kind.index );

        if ( info.type == MP2::OBJ_MONSTER ) {
            object.group = groupTitle( Maps::ObjectGroup::MONSTERS );
            for ( const MapPart & part : tile.ground ) {
                if ( part.icnType == MP2::OBJ_ICN_TYPE_MONS32 ) {
                    object.name = Monster( part.icnIndex + 1 ).GetName();
                }
            }
        }
        else if ( info.type == MP2::OBJ_MINE ) {
            // All mines look the same except for what lies in front of the entrance.
            constexpr std::array<int, 5> resources = { Resource::ORE, Resource::SULFUR, Resource::CRYSTAL, Resource::GEMS, Resource::GOLD };
            object.group = groupTitle( Maps::ObjectGroup::ADVENTURE_MINES );
            object.name = Maps::GetMineName( Resource::UNKNOWN );
            for ( const std::vector<MapPart> * parts : { &tile.ground, &tile.top } ) {
                for ( const MapPart & part : *parts ) {
                    if ( part.icnType == MP2::OBJ_ICN_TYPE_EXTRAOVR && part.icnIndex < resources.size() ) {
                        object.name = Maps::GetMineName( resources[part.icnIndex] );
                    }
                }
            }
        }

        const bool isMonster = object.group == groupTitle( Maps::ObjectGroup::MONSTERS );
        if ( isMonster && info.value > 0 ) {
            object.properties.push_back( { "Count", info.value } );
        }
        return object;
    }

    void addDetails( const std::vector<uint8_t> & block, const TileInfo & info, const uint32_t uid, MapObject & object, MapTiles & tiles )
    {
        Reader reader( block );
        switch ( info.type ) {
        case MP2::OBJ_CASTLE:
        case MP2::OBJ_RANDOM_TOWN:
        case MP2::OBJ_RANDOM_CASTLE:
            if ( block.size() == MP2::MP2_CASTLE_STRUCTURE_SIZE ) {
                int owner = 0;
                readTown( reader, object, owner );
                if ( owner < colorCount ) {
                    tiles.owners[uid] = owner;
                }
            }
            break;
        case MP2::OBJ_HERO:
        case MP2::OBJ_JAIL:
            if ( block.size() == MP2::MP2_HEROES_STRUCTURE_SIZE ) {
                readHero( reader, object );
            }
            break;
        case MP2::OBJ_SIGN:
        case MP2::OBJ_BOTTLE:
            if ( block.size() >= MP2::MP2_SIGN_STRUCTURE_MIN_SIZE && block[0] == 1 ) {
                reader.seek( 9 );
                addText( object.properties, "Text", reader.remainingText() );
            }
            break;
        case MP2::OBJ_EVENT:
            if ( block.size() >= MP2::MP2_EVENT_STRUCTURE_MIN_SIZE && block[0] == 1 ) {
                readEvent( reader, object );
            }
            break;
        case MP2::OBJ_SPHINX:
            if ( block.size() >= MP2::MP2_RIDDLE_STRUCTURE_MIN_SIZE && block[0] == 0 ) {
                readSphinx( reader, object );
            }
            break;
        default:
            break;
        }
    }

    // A block that belongs to no tile.
    void addGlobalBlock( const std::vector<uint8_t> & block, std::vector<std::string> & events, std::vector<std::string> & rumors )
    {
        Reader reader( block );
        if ( block.empty() || block[0] != 0 ) {
            return;
        }
        if ( block.size() >= MP2::MP2_EVENT_STRUCTURE_MIN_SIZE && block[42] == 1 ) {
            reader.seek( 1 );
            std::string text;
            for ( const std::string & resource : readResources( reader ) ) {
                text += ", " + resource;
            }
            reader.seek( 33 );
            const int first = reader.u16();
            const int period = reader.u16();
            reader.seek( 49 );
            const std::string message = reader.remainingText();
            events.push_back( describeEventDay( first, period ) + text + ( message.empty() ? "" : ": " + message ) );
        }
        else if ( block.size() >= MP2::MP2_RUMOR_STRUCTURE_MIN_SIZE ) {
            reader.seek( 8 );
            rumors.push_back( reader.remainingText() );
        }
    }
}

namespace h2::detail
{
    MapHeader readMp2Header( const std::vector<uint8_t> & bytes )
    {
        Reader reader( bytes );
        if ( reader.u32() != 0x5C ) {
            throw std::runtime_error( "not a map" );
        }

        MapHeader result;
        reader.seek( 58 );
        result.name = reader.text( 16 );
        reader.seek( mp2HeaderSize - 8 );
        const uint32_t width = reader.u32();
        const uint32_t height = reader.u32();
        constexpr std::array<uint32_t, 4> sizes = { 36, 72, 108, 144 };
        if ( width != height || std::find( sizes.begin(), sizes.end(), width ) == sizes.end() ) {
            throw std::runtime_error( "unsupported map size " + std::to_string( width ) + " x " + std::to_string( height ) );
        }
        result.size = static_cast<int>( width );
        return result;
    }

    Map loadMp2( const std::vector<uint8_t> & bytes, const bool isExpansion )
    {
        const MapHeader header = readMp2Header( bytes );
        Map map;
        map.name = header.name;
        map.size = header.size;

        Reader reader( bytes );
        reader.seek( 118 );
        map.description = reader.text( 200 );
        map.properties = describeRules( readRules( bytes, isExpansion ), map.size );

        auto tiles = std::make_shared<MapTiles>();
        tiles->size = map.size;
        tiles->tiles.resize( static_cast<size_t>( map.size ) * static_cast<size_t>( map.size ) );
        std::vector<TileInfo> infos( tiles->tiles.size() );

        // Further parts of tiles come after the tiles, as linked lists.
        const size_t addonStart = mp2HeaderSize + tiles->tiles.size() * MP2::MP2_TILE_STRUCTURE_SIZE;
        reader.seek( addonStart );
        const size_t addonCount = reader.u32();
        const auto addonPosition = [&]( const size_t index ) { return addonStart + MP2::MP2_ADDON_COUNT_SIZE + index * MP2::MP2_ADDON_STRUCTURE_SIZE; };
        if ( addonCount > bytes.size() / MP2::MP2_ADDON_STRUCTURE_SIZE ) {
            throw std::runtime_error( "the file ends too early" );
        }

        constexpr int unknownType = MP2::OBJ_ICN_TYPE_UNKNOWN;
        for ( size_t i = 0; i < tiles->tiles.size(); ++i ) {
            MapTile & tile = tiles->tiles[i];
            reader.seek( mp2HeaderSize + i * MP2::MP2_TILE_STRUCTURE_SIZE );
            tile.terrainIndex = static_cast<uint16_t>( reader.u16() );
            const int groundType = reader.u8() >> 2;
            const int groundIndex = reader.u8();
            const int quantity1 = reader.u8();
            const int quantity2 = reader.u8();
            const int topType = reader.u8() >> 2;
            const int topIndex = reader.u8();
            tile.terrainFlags = static_cast<uint8_t>( reader.u8() );
            const int type = reader.u8();
            auto addon = static_cast<size_t>( reader.u16() );
            const uint32_t groundUid = reader.u32();
            const uint32_t topUid = reader.u32();

            if ( groundType != unknownType ) {
                tile.ground.push_back( makePart( groundUid, groundType, groundIndex, quantity1 ) );
            }
            if ( topType == MP2::OBJ_ICN_TYPE_OBJNCRCK && topIndex == 226 ) {
                // The original editor puts this part of a crack on the wrong layer.
                tile.ground.push_back( makePart( topUid, topType, topIndex, Maps::TERRAIN_LAYER ) );
            }
            else if ( topType != unknownType ) {
                tile.top.push_back( makePart( topUid, topType, topIndex, Maps::OBJECT_LAYER ) );
            }

            for ( size_t count = 0; addon > 0 && addon < addonCount && count < addonCount; ++count ) {
                reader.seek( addonPosition( addon ) );
                addon = static_cast<size_t>( reader.u16() );
                const int addonGroundType = ( reader.u8() * 2 & 0xFF ) >> 2;
                const int addonGroundIndex = reader.u8();
                const int layer = reader.u8();
                const int addonTopType = reader.u8() >> 2;
                const int addonTopIndex = reader.u8();
                const uint32_t addonGroundUid = reader.u32();
                const uint32_t addonTopUid = reader.u32();
                if ( addonGroundType != unknownType ) {
                    tile.ground.push_back( makePart( addonGroundUid, addonGroundType, addonGroundIndex, layer ) );
                }
                if ( addonTopType != unknownType ) {
                    tile.top.push_back( makePart( addonTopUid, addonTopType, addonTopIndex, Maps::OBJECT_LAYER ) );
                }
            }
            sortParts( tile );

            infos[i] = { correctType( type, tile ), ( quantity2 << 8 | quantity1 ) >> 3 };
            if ( infos[i].type == MP2::OBJ_ABANDONED_MINE ) {
                tiles->hauntedTiles.push_back( i );
            }
            else if ( MapPart * main = mainPart( tile ); main != nullptr ) {
                if ( infos[i].type == MP2::OBJ_BOAT ) {
                    // The original editor shows boats differently than the game.
                    main->icnType = MP2::OBJ_ICN_TYPE_BOAT32;
                    main->icnIndex = 18;
                }
                else if ( infos[i].type == MP2::OBJ_NON_ACTION_OASIS && main->icnType == MP2::OBJ_ICN_TYPE_OBJNDSRT
                          && ( main->icnIndex == 105 || main->icnIndex == 106 ) ) {
                    // These two are the tops of palms.
                    tile.top.push_back( *main );
                    tile.ground.erase( tile.ground.begin() + ( main - tile.ground.data() ) );
                }
            }
        }

        std::map<int, size_t> objectOfBlock;
        std::vector<size_t> tileOfObject;
        for ( size_t i = 0; i < infos.size(); ++i ) {
            if ( !MP2::isOffGameActionObject( infos[i].type ) ) {
                continue;
            }
            MapObject object = makeObject( tiles->tiles[i], infos[i] );
            object.x = static_cast<int>( i ) % map.size;
            object.y = static_cast<int>( i ) / map.size;
            // Events are invisible, so whatever is there belongs to something else.
            if ( const MapPart * main = mainPart( tiles->tiles[i] ); main != nullptr && infos[i].type != MP2::OBJ_EVENT ) {
                object.uid = main->uid;
            }
            if ( MP2::doesObjectNeedExtendedMetadata( infos[i].type ) ) {
                objectOfBlock.emplace( infos[i].value, map.objects.size() );
            }
            map.objects.push_back( std::move( object ) );
            tileOfObject.push_back( i );
        }

        // Skip the positions of towns and mines, which the tiles already tell, and the number of obelisks.
        reader.seek( addonPosition( addonCount ) + MP2::MP2_CASTLE_COUNT * MP2::MP2_CASTLE_POSITION_SIZE
                     + MP2::MP2_CAPTURE_OBJECT_COUNT * MP2::MP2_CAPTURE_OBJECT_POSITION_SIZE + 1 );
        int blockCount = 0;
        while ( const int number = reader.u16() ) {
            blockCount = number - 1;
        }

        std::vector<std::string> events;
        std::vector<std::string> rumors;
        for ( int i = 1; i <= blockCount; ++i ) {
            const auto size = static_cast<size_t>( reader.u16() );
            const size_t begin = reader.position();
            if ( begin + size > bytes.size() ) {
                throw std::runtime_error( "the file ends too early" );
            }
            const auto first = bytes.begin() + static_cast<std::ptrdiff_t>( begin );
            const std::vector<uint8_t> block( first, first + static_cast<std::ptrdiff_t>( size ) );
            reader.skip( size );

            if ( const auto it = objectOfBlock.find( i ); it != objectOfBlock.end() ) {
                const size_t tile = tileOfObject[it->second];
                const MapPart * main = mainPart( tiles->tiles[tile] );
                addDetails( block, infos[tile], main == nullptr ? 0 : main->uid, map.objects[it->second], *tiles );
            }
            else {
                addGlobalBlock( block, events, rumors );
            }
        }
        addList( map.properties, "Timed events", std::move( events ) );
        addList( map.properties, "Rumors", std::move( rumors ) );

        map.tiles = std::move( tiles );
        return map;
    }
}
