#include "h2core/map.h"

#include <algorithm>
#include <array>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "asset_builder.h"
#include "campaign_data.h"
#include "campaign_scenariodata.h"
#include "files.h"
#include "ground.h"
#include "map_object_info.h"
#include "map_tiles.h"
#include "text.h"

namespace fs = std::filesystem;

namespace
{
    struct Format
    {
        const char * extension;
        const char * title;
    };

    // In the order of the catalog.
    constexpr std::array<Format, 5> formats = { { { ".mp2", "The Succession Wars" },
                                                  { ".mx2", "The Price of Loyalty" },
                                                  { ".h2c", "Campaigns of The Succession Wars" },
                                                  { ".hxc", "Campaigns of The Price of Loyalty" },
                                                  { ".fh2m", "Maps for fheroes2" } } };

    // In GROUND32.TIL. fheroes2 does not expect any other numbers.
    constexpr uint16_t terrainImageCount = 432;

    // Returns formats.size() if it is not a map.
    size_t formatOf( const fs::path & path )
    {
        const std::string extension = path.extension().u8string();
        const auto it = std::find_if( formats.begin(), formats.end(),
                                      [&extension]( const Format & format ) { return h2::detail::equalsIgnoreCase( format.extension, extension ); } );
        return static_cast<size_t>( it - formats.begin() );
    }

    // The files themselves do not say whether they are for the expansion.
    bool isExpansion( const fs::path & path )
    {
        const std::string extension = path.extension().u8string();
        return h2::detail::equalsIgnoreCase( extension, ".mx2" ) || h2::detail::equalsIgnoreCase( extension, ".hxc" );
    }

    bool isFh2m( const fs::path & path )
    {
        return h2::detail::equalsIgnoreCase( path.extension().u8string(), ".fh2m" );
    }

    struct Scenario
    {
        int campaign; // a value of fheroes2's CampaignID
        const char * name;
    };

    constexpr int campaignCount = Campaign::VOYAGE_HOME_CAMPAIGN + 1;

    // The files of the campaigns are CAMPG01.H2C and so on for Roland, CAMPE01.H2C for Archibald, and for the expansion
    // CAMP1_01.HXC up to CAMP4_04.HXC. Returns nothing if it is none of them.
    std::optional<Scenario> scenarioOf( const fs::path & path )
    {
        const std::string name = h2::detail::toLower( path.filename().u8string() );
        const auto isDigit = [&name]( const size_t i ) { return name[i] >= '0' && name[i] <= '9'; };
        if ( name.size() < 11 || name.compare( 0, 4, "camp" ) != 0 ) {
            return std::nullopt;
        }

        int campaign = 0;
        size_t position = 0; // of the two digits of the scenario
        if ( ( name[4] == 'g' || name[4] == 'e' ) && name.compare( name.size() - 4, 4, ".h2c" ) == 0 ) {
            campaign = name[4] == 'g' ? Campaign::ROLAND_CAMPAIGN : Campaign::ARCHIBALD_CAMPAIGN;
            position = 5;
        }
        else if ( name[4] >= '1' && name[4] <= '4' && name[5] == '_' && name.compare( name.size() - 4, 4, ".hxc" ) == 0 ) {
            campaign = Campaign::PRICE_OF_LOYALTY_CAMPAIGN + name[4] - '1';
            position = 6;
        }
        else {
            return std::nullopt;
        }
        if ( !isDigit( position ) || !isDigit( position + 1 ) ) {
            return std::nullopt;
        }

        const std::vector<Campaign::ScenarioData> & scenarios = Campaign::CampaignData::getCampaignData( campaign ).getAllScenarios();
        auto number = static_cast<size_t>( ( name[position] - '0' ) * 10 + name[position + 1] - '0' );
        const std::string rest = name.substr( position + 2, name.size() - position - 6 );
        if ( rest == "b" && position == 5 && number == 5 ) {
            number = scenarios.size(); // changing sides comes last in fheroes2
        }
        else if ( !rest.empty() ) {
            return std::nullopt;
        }
        if ( number < 1 || number > scenarios.size() ) {
            return std::nullopt;
        }
        return Scenario{ campaign, scenarios[number - 1].getScenarioName() };
    }

    std::string idOf( const fs::path & path )
    {
        return h2::detail::makeId( path.filename().u8string() );
    }

    h2::MapHeader readHeader( const fs::path & path )
    {
        if ( !isFh2m( path ) ) {
            return h2::detail::readMp2Header( h2::detail::readBytes( path, h2::detail::mp2HeaderSize ) );
        }
        // These files are small.
        try {
            const h2::Map map = h2::detail::loadFh2m( h2::detail::readBytes( path ) );
            return { map.name, map.size };
        }
        catch ( const h2::UnsupportedMapVersion & ) {
            // Listed by its file name.
            return {};
        }
    }

    h2::MapFile describeFile( const fs::directory_entry & entry, const h2::MapHeaderCache & cache )
    {
        const fs::path & path = entry.path();
        const auto read = [&path]() { return readHeader( path ); };
        const h2::MapHeader header = cache ? cache( entry, read ) : read();
        h2::MapFile file;
        file.name = header.name;
        file.size = header.size;
        file.path = path;
        file.id = idOf( path );
        if ( const std::optional<Scenario> scenario = scenarioOf( path ) ) {
            file.name = scenario->name;
        }
        else if ( file.name.empty() ) {
            file.name = path.stem().u8string();
        }
        return file;
    }

    void findMapFiles( const fs::path & dir, std::vector<fs::directory_entry> & files )
    {
        std::error_code ec;
        for ( fs::directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) ) {
            if ( h2::isMapFile( it->path() ) ) {
                files.push_back( *it );
            }
        }
    }

    // The groups are first those of the campaigns, then one for each format.
    void addMap( const fs::directory_entry & file, const h2::MapHeaderCache & cache, std::vector<h2::MapGroup> & groups )
    {
        const fs::path & path = file.path();
        const std::optional<Scenario> scenario = scenarioOf( path );
        std::vector<h2::MapFile> & maps = groups[scenario ? static_cast<size_t>( scenario->campaign ) : campaignCount + formatOf( path )].maps;
        const std::string id = idOf( path );
        if ( std::any_of( maps.begin(), maps.end(), [&id]( const h2::MapFile & map ) { return map.id == id; } ) ) {
            return;
        }
        try {
            maps.push_back( describeFile( file, cache ) );
        }
        catch ( const std::runtime_error & ) {
            // Not worth to stop for, there can be anything in this folder.
        }
    }

    // The colors of the game's overview, as indices into its palette.
    enum : uint8_t
    {
        roadColor = 0x7A,
        neutralColor = 0x0A,
        itemColor = 0x10
    };
    constexpr std::array<uint8_t, h2::detail::colorCount> playerColors = { 0x47, 0x5D, 0xBD, 0x70, 0xCA, 0x87 };

    uint8_t groundColor( const uint16_t terrainIndex )
    {
        switch ( Maps::Ground::getGroundByImageIndex( terrainIndex ) ) {
        case Maps::Ground::DESERT:
            return 0x76;
        case Maps::Ground::SNOW:
            return 0x0D;
        case Maps::Ground::SWAMP:
            return 0x68;
        case Maps::Ground::WASTELAND:
            return 0xCE;
        case Maps::Ground::BEACH:
            return 0x29;
        case Maps::Ground::LAVA:
            return 0x20;
        case Maps::Ground::DIRT:
            return 0x36;
        case Maps::Ground::GRASS:
            return 0x62;
        case Maps::Ground::WATER:
            return 0x4D;
        default:
            return 0;
        }
    }

    uint8_t tileColor( const h2::detail::MapTiles & tiles, const h2::detail::MapTile & tile )
    {
        const auto ownerColor = [&tiles]( const uint32_t uid ) {
            const auto it = tiles.owners.find( uid );
            return it == tiles.owners.end() ? static_cast<uint8_t>( neutralColor ) : playerColors[static_cast<size_t>( it->second )];
        };

        bool isDark = false;
        bool hasRoad = false;
        const auto inspect = [&]( const h2::detail::MapPart & part ) -> int {
            switch ( part.icnType ) {
            case MP2::OBJ_ICN_TYPE_OBJNTOWN:
            case MP2::OBJ_ICN_TYPE_OBJNTWRD:
                return part.layer == Maps::OBJECT_LAYER ? ownerColor( part.uid ) : -1;
            case MP2::OBJ_ICN_TYPE_MINIHERO:
                return playerColors[std::min<size_t>( part.icnIndex / 7, playerColors.size() - 1 )];
            default:
                break;
            }
            hasRoad = hasRoad || Maps::Tile::isSpriteRoad( part.icnType, part.icnIndex );
            switch ( Maps::getObjectTypeByIcn( part.icnType, part.icnIndex ) ) {
            case MP2::OBJ_LIGHTHOUSE:
            case MP2::OBJ_ALCHEMIST_LAB:
            case MP2::OBJ_MINE:
            case MP2::OBJ_SAWMILL:
            case MP2::OBJ_NON_ACTION_LIGHTHOUSE:
            case MP2::OBJ_NON_ACTION_ALCHEMIST_LAB:
            case MP2::OBJ_NON_ACTION_MINE:
            case MP2::OBJ_NON_ACTION_SAWMILL:
                return ownerColor( part.uid );
            case MP2::OBJ_ARTIFACT:
            case MP2::OBJ_RESOURCE:
                return itemColor;
            case MP2::OBJ_MOUNTAINS:
            case MP2::OBJ_TREES:
                isDark = true;
                break;
            default:
                break;
            }
            return -1;
        };
        // The most important part comes last.
        for ( const std::vector<h2::detail::MapPart> * parts : { &tile.ground, &tile.top } ) {
            for ( auto part = parts->rbegin(); part != parts->rend(); ++part ) {
                if ( const int color = inspect( *part ); color >= 0 ) {
                    return static_cast<uint8_t>( color );
                }
            }
        }
        if ( hasRoad ) {
            return roadColor;
        }
        return static_cast<uint8_t>( groundColor( tile.terrainIndex ) + ( isDark ? 3 : 0 ) );
    }
}

namespace h2
{
    void detail::sortParts( MapTile & tile )
    {
        // Flags belong to another part on the same layer, so they come after it.
        std::stable_sort( tile.ground.begin(), tile.ground.end(), []( const MapPart & a, const MapPart & b ) {
            const bool isFlagA = a.icnType == MP2::OBJ_ICN_TYPE_FLAG32;
            const bool isFlagB = b.icnType == MP2::OBJ_ICN_TYPE_FLAG32;
            return a.layer != b.layer ? a.layer > b.layer : !isFlagA && isFlagB;
        } );
    }

    detail::MapPart * detail::mainPart( MapTile & tile )
    {
        const auto it = std::find_if( tile.ground.rbegin(), tile.ground.rend(), []( const MapPart & part ) { return part.icnType != MP2::OBJ_ICN_TYPE_FLAG32; } );
        return it == tile.ground.rend() ? nullptr : &*it;
    }

    std::vector<MapGroup> mapCatalog( const GameData & data, const std::vector<fs::path> & fheroes2Dirs, const MapProgress & progress,
                                      const MapHeaderCache & cache )
    {
        std::vector<MapGroup> groups;
        for ( int i = 0; i < campaignCount; ++i ) {
            groups.push_back( { std::string( "Campaign: " ) + Campaign::getCampaignName( i ), {} } );
        }
        for ( const Format & format : formats ) {
            groups.push_back( { format.title, {} } );
        }

        std::vector<fs::directory_entry> files;
        if ( const fs::path dir = detail::findChild( data.gameDir(), "maps" ); !dir.empty() ) {
            findMapFiles( dir, files );
        }
        for ( const fs::path & fheroes2Dir : fheroes2Dirs ) {
            // They can also have copies of the original maps, but those belong to the game folder that is open.
            std::vector<fs::directory_entry> found;
            if ( const fs::path dir = detail::findChild( fheroes2Dir, "maps" ); !dir.empty() ) {
                findMapFiles( dir, found );
            }
            std::copy_if( found.begin(), found.end(), std::back_inserter( files ), []( const fs::directory_entry & entry ) { return isFh2m( entry.path() ); } );
        }
        for ( size_t i = 0; i < files.size(); ++i ) {
            if ( progress ) {
                progress( i, files.size() );
            }
            addMap( files[i], cache, groups );
        }

        for ( MapGroup & group : groups ) {
            // The file names of campaign maps are in the order in which they are played.
            const bool isCampaign = group.title.find( "Campaign" ) == 0;
            std::sort( group.maps.begin(), group.maps.end(), [isCampaign]( const MapFile & a, const MapFile & b ) {
                return isCampaign ? a.id < b.id : std::make_pair( detail::toLower( a.name ), a.id ) < std::make_pair( detail::toLower( b.name ), b.id );
            } );
        }
        // The campaigns go between the maps of the game and those for fheroes2.
        std::rotate( groups.begin(), groups.begin() + campaignCount, groups.begin() + campaignCount + 2 );
        groups.erase( std::remove_if( groups.begin(), groups.end(), []( const MapGroup & group ) { return group.maps.empty(); } ), groups.end() );
        return groups;
    }

    const MapFile * findMap( const std::vector<MapGroup> & catalog, const std::string_view name )
    {
        // The file name goes first because a title can belong to several maps.
        const auto byFile = [name]( const MapFile & map ) {
            return detail::equalsIgnoreCase( map.id, name ) || detail::equalsIgnoreCase( map.path.filename().u8string(), name );
        };
        const auto byName = [name]( const MapFile & map ) { return detail::equalsIgnoreCase( map.name, name ); };
        for ( const MapGroup & group : catalog ) {
            if ( const auto it = std::find_if( group.maps.begin(), group.maps.end(), byFile ); it != group.maps.end() ) {
                return &*it;
            }
        }
        for ( const MapGroup & group : catalog ) {
            if ( const auto it = std::find_if( group.maps.begin(), group.maps.end(), byName ); it != group.maps.end() ) {
                return &*it;
            }
        }
        return nullptr;
    }

    bool isMapFile( const fs::path & path )
    {
        return formatOf( path ) != formats.size();
    }

    Map loadMap( const fs::path & path )
    {
        const std::vector<uint8_t> bytes = detail::readBytes( path );
        try {
            Map map = isFh2m( path ) ? detail::loadFh2m( bytes ) : detail::loadMp2( bytes, isExpansion( path ) );
            if ( std::any_of( map.tiles->tiles.begin(), map.tiles->tiles.end(),
                              []( const detail::MapTile & tile ) { return tile.terrainIndex >= terrainImageCount; } ) ) {
                throw std::runtime_error( "damaged: unknown terrain" );
            }
            map.id = idOf( path );
            if ( const std::optional<Scenario> scenario = scenarioOf( path ) ) {
                // The files have names like "Evil 1" that the game never shows.
                map.properties.insert( map.properties.begin() + 1,
                                       { { "Campaign", std::string( Campaign::getCampaignName( scenario->campaign ) ) }, { "Title in the file", map.name } } );
                map.name = scenario->name;
            }
            else if ( map.name.empty() ) {
                map.name = path.stem().u8string();
            }
            return map;
        }
        catch ( const std::runtime_error & error ) {
            throw std::runtime_error( path.filename().u8string() + ": " + error.what() );
        }
    }

    Image drawOverview( const Map & map )
    {
        Image image;
        image.width = map.size;
        image.height = map.size;
        for ( const detail::MapTile & tile : map.tiles->tiles ) {
            image.pixels.push_back( tileColor( *map.tiles, tile ) );
        }
        return image;
    }
}
