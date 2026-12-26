#include "h2core/catalog.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <string_view>
#include <utility>

#include "ground.h"
#include "text.h"

namespace
{
    struct Rule
    {
        std::string_view prefix;
        std::string_view group; // levels are separated by '/'
    };

    // The game has no such grouping, it is derived from file names. The first matching prefix wins.
    constexpr Rule rules[] = {
        { "MONH", "Units/Portraits" },
        { "PORT00", "Heroes/Portraits" },
        { "PORTMEDI", "Heroes/Portraits" },
        { "MINIPORT", "Heroes/Portraits" },
        { "CMBTHRO", "Heroes/In battle" },
        { "CMBTCAP", "Heroes/In battle" },
        { "HEROFL", "Heroes/In battle" },
        { "BARB32", "Heroes/On map" },
        { "KNGT32", "Heroes/On map" },
        { "NECR32", "Heroes/On map" },
        { "SORC32", "Heroes/On map" },
        { "WRLK32", "Heroes/On map" },
        { "WZRD32", "Heroes/On map" },
        { "BOAT", "Heroes/On map" },
        { "SHADOW32", "Heroes/On map" },
        { "FROTH", "Heroes/On map" },
        { "TWNB", "Towns/Barbarian" },
        { "TWNK", "Towns/Knight" },
        { "TWNN", "Towns/Necromancer" },
        { "TWNS", "Towns/Sorceress" },
        { "TWNW", "Towns/Warlock" },
        { "TWNZ", "Towns/Wizard" },
        { "TOWNBKG", "Towns/Backgrounds" },
        { "CSTL", "Towns/Construction" },
        { "MAGEGLD", "Towns/Mage guilds" },
        { "CBKG", "Battlefield/Backgrounds" },
        { "FRNG", "Battlefield/Borders" },
        { "COBJ", "Battlefield/Obstacles" },
        { "COVR", "Battlefield/Ground covers" },
        { "CASTBKG", "Battlefield/Castles" },
        { "CASTLE", "Battlefield/Castles" },
        { "MOAT", "Battlefield/Castles" },
        { "KEEP", "Battlefield/Castles" },
        { "CATAPULT", "Battlefield/Castles" },
        { "BOULDER", "Battlefield/Castles" },
        { "CMBT", "Battlefield/Interface" },
        { "WINCMB", "Battlefield/Interface" },
        { "MTN", "Adventure map/Mountains" },
        { "TRE", "Adventure map/Trees" },
        { "OBJN", "Adventure map/Objects" },
        { "X_LOC", "Adventure map/Objects" },
        { "EXTRAOVR", "Adventure map/Objects" },
        { "OBJPALET", "Adventure map/Objects" },
        { "ARTIFACT", "Artifacts" },
        { "ART32", "Artifacts" },
        { "ARTFX", "Artifacts" },
        { "MINIMON", "Adventure map/Units" },
        { "MONS32", "Adventure map/Units" },
        { "ROAD", "Adventure map/Roads and rivers" },
        { "STREAM", "Adventure map/Roads and rivers" },
        { "ROUTE", "Adventure map/Roads and rivers" },
        { "CLOP32", "Adventure map/Fog" },
        { "CTRACK", "Campaign" },
        { "CAMP", "Campaign" },
        { "X_", "Campaign" },
        { "BERZERK", "Spells" },
        { "BLESS", "Spells" },
        { "BLIND", "Spells" },
        { "BLUEFIRE", "Spells" },
        { "CLOUDLUK", "Spells" },
        { "COLDR", "Spells" },
        { "CURSE", "Spells" },
        { "DISRRAY", "Spells" },
        { "DRAGSLAY", "Spells" },
        { "ELECTRIC", "Spells" },
        { "FIREBAL", "Spells" },
        { "HASTE", "Spells" },
        { "HYPNOTIZ", "Spells" },
        { "ICECLOUD", "Spells" },
        { "LICHCLOD", "Spells" },
        { "MAGIC0", "Spells" },
        { "MANA", "Spells" },
        { "METEOR", "Spells" },
        { "PARALYZE", "Spells" },
        { "PHYSICAL", "Spells" },
        { "REDDEATH", "Spells" },
        { "REDFIRE", "Spells" },
        { "SHIELD", "Spells" },
        { "SMALCLOD", "Spells" },
        { "SPARKS", "Spells" },
        { "SPELLS", "Spells" },
        { "SPELLIN", "Spells" },
        { "STELSKIN", "Spells" },
        { "STONSKIN", "Spells" },
        { "STORM", "Spells" },
        { "YINYANG", "Spells" },
        { "ADVMBW", "Cursors/Adventure map" },
        { "CMSEBW", "Cursors/Battle" },
        { "SPELBW", "Cursors/Spells" },
        { "ADVMCO", "Cursors" },
        { "CMSECO", "Cursors" },
        { "SPELCO", "Cursors" },
    };

    // Groups listed here come first, in this order. The rest follows alphabetically.
    constexpr std::string_view groupOrder[] = { "Units", "Heroes", "Towns", "Adventure map", "Battlefield", "Spells", "Artifacts", "Campaign", "Cursors" };

    bool startsWith( const std::string_view text, const std::string_view prefix )
    {
        return text.substr( 0, prefix.size() ) == prefix;
    }

    bool endsWith( const std::string_view text, const std::string_view suffix )
    {
        return text.size() >= suffix.size() && text.substr( text.size() - suffix.size() ) == suffix;
    }

    std::string capitalized( const std::string_view text )
    {
        std::string result( text );
        if ( !result.empty() ) {
            result.front() = static_cast<char>( std::toupper( static_cast<unsigned char>( result.front() ) ) );
        }
        return result;
    }

    h2::ImageGroup & findOrAdd( h2::ImageGroup & root, std::string_view path )
    {
        h2::ImageGroup * group = &root;
        while ( !path.empty() ) {
            const size_t separator = path.find( '/' );
            const std::string_view title = path.substr( 0, separator );
            path = separator == std::string_view::npos ? std::string_view{} : path.substr( separator + 1 );

            auto it = std::find_if( group->groups.begin(), group->groups.end(), [title]( const h2::ImageGroup & child ) { return child.title == title; } );
            if ( it == group->groups.end() ) {
                it = group->groups.insert( group->groups.end(), h2::ImageGroup{ std::string( title ), {}, {} } );
            }
            group = &*it;
        }
        return *group;
    }

    std::set<std::string> fileNames( const h2::GameData & data, const std::string_view extension )
    {
        std::set<std::string> names;
        for ( const h2::AggArchive & archive : data.archives() ) {
            for ( const h2::ArchiveEntry & entry : archive.entries() ) {
                if ( endsWith( entry.name, extension ) ) {
                    names.insert( entry.name );
                }
            }
        }
        return names;
    }

    std::string titleFor( const std::string & file )
    {
        // MONH0000 to MONH0065 are numbered like the units.
        if ( startsWith( file, "MONH" ) && file.size() == 12 ) {
            const size_t index = static_cast<size_t>( std::strtoul( file.substr( 4, 4 ).c_str(), nullptr, 10 ) );
            if ( index < h2::units().size() ) {
                return h2::units()[index].name;
            }
        }
        return file;
    }

    std::string groupFor( const std::string_view file )
    {
        if ( endsWith( file, "MSL.ICN" ) ) {
            return "Units/Missiles";
        }
        const auto rule = std::find_if( std::begin( rules ), std::end( rules ), [file]( const Rule & r ) { return startsWith( file, r.prefix ); } );
        return rule == std::end( rules ) ? "Interface and other" : std::string( rule->group );
    }

    // The kinds of terrain in GROUND32.TIL, in the order of the file.
    std::vector<h2::ImageRange> terrainRanges()
    {
        std::vector<h2::ImageRange> ranges;
        int32_t last = Maps::Ground::UNKNOWN;
        bool hasSample = false;
        for ( uint16_t i = 0; i < Maps::Ground::MAX_IMAGE_INDEX; ++i ) {
            const int32_t ground = Maps::Ground::getGroundByImageIndex( i );
            if ( ground != last ) {
                ranges.push_back( { Maps::Ground::String( ground ), i, 0, i } );
                last = ground;
                hasSample = false;
            }
            ++ranges.back().count;
            // One without a border to another terrain and without stones or plants.
            if ( !hasSample && !Maps::Ground::isTerrainTransitionImage( i ) && !Maps::Ground::doesTerrainImageIndexContainEmbeddedObjects( i ) ) {
                ranges.back().sample = i;
                hasSample = true;
            }
        }
        return ranges;
    }
}

namespace h2
{
    ImageGroup spriteCatalog( const GameData & data )
    {
        ImageGroup root;
        root.title = "Sprites";

        std::set<std::string> names = fileNames( data, ".ICN" );
        names.merge( fileNames( data, ".BMP" ) );

        for ( const Unit & unit : units() ) {
            if ( names.erase( unit.spriteFile ) > 0 ) {
                findOrAdd( root, "Units/" + capitalized( raceName( unit.race ) ) ).files.push_back( { unit.spriteFile, unit.name } );
            }
        }
        for ( const std::string & name : names ) {
            findOrAdd( root, groupFor( name ) ).files.push_back( { name, titleFor( name ) } );
        }

        const auto rank = []( const ImageGroup & group ) { return std::find( std::begin( groupOrder ), std::end( groupOrder ), group.title ) - std::begin( groupOrder ); };
        std::stable_sort( root.groups.begin(), root.groups.end(), [&rank]( const ImageGroup & a, const ImageGroup & b ) { return rank( a ) < rank( b ); } );
        return root;
    }

    ImageGroup tileCatalog( const GameData & data )
    {
        const std::map<std::string, std::string> titles = { { "GROUND32.TIL", "Terrain" }, { "CLOF32.TIL", "Fog" }, { "STON.TIL", "Stone" } };

        ImageGroup root;
        root.title = "Tiles";
        for ( const std::string & name : fileNames( data, ".TIL" ) ) {
            const auto title = titles.find( name );
            root.files.push_back( { name, title == titles.end() ? name : title->second } );
            if ( name == "GROUND32.TIL" ) {
                root.files.back().ranges = terrainRanges();
            }
        }
        return root;
    }
}
