// Texts about maps, the same for all file formats.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

#include "artifact.h"
#include "map_tiles.h"
#include "maps_fileinfo.h"
#include "monster.h"
#include "race.h"

namespace
{
    std::string position( const int x, const int y )
    {
        return std::to_string( x ) + ", " + std::to_string( y );
    }

    std::string raceTitle( const int race )
    {
        switch ( race ) {
        case Race::MULT:
            return "Multiple"; // several towns of different types
        case Race::RAND:
            return "Random";
        case Race::NONE:
            return "None";
        default:
            return Race::String( race );
        }
    }

    std::string colorList( const int colors )
    {
        std::string text;
        for ( int i = 0; i < h2::detail::colorCount; ++i ) {
            if ( ( colors >> i & 1 ) != 0 ) {
                text += ( text.empty() ? "" : ", " ) + h2::detail::colorName( i );
            }
        }
        return text;
    }

    std::string describeVictory( const h2::detail::MapRules & rules )
    {
        std::string text;
        switch ( rules.victory ) {
        case Maps::FileInfo::VICTORY_DEFEAT_EVERYONE:
            return "Defeat all enemies";
        case Maps::FileInfo::VICTORY_CAPTURE_TOWN:
            text = "Capture the town at " + position( rules.victoryX, rules.victoryY );
            break;
        case Maps::FileInfo::VICTORY_KILL_HERO:
            text = "Defeat the hero at " + position( rules.victoryX, rules.victoryY );
            break;
        case Maps::FileInfo::VICTORY_OBTAIN_ARTIFACT:
            text = "Find the artifact: ";
            text += rules.victoryValue == Artifact::UNKNOWN ? "Ultimate Artifact" : Artifact( rules.victoryValue ).GetName();
            break;
        case Maps::FileInfo::VICTORY_DEFEAT_OTHER_SIDE:
            return "Defeat the other side, " + colorList( rules.alliedColors ) + " against " + colorList( rules.colors & ~rules.alliedColors );
        case Maps::FileInfo::VICTORY_COLLECT_ENOUGH_GOLD:
            text = "Own " + std::to_string( rules.victoryValue ) + " gold";
            break;
        default:
            return "Unknown";
        }
        if ( rules.allowsNormalVictory ) {
            text += ", or defeat all enemies";
        }
        if ( rules.computerCanWinToo ) {
            text += " (computer players can win this way too)";
        }
        return text;
    }

    std::string describeLoss( const h2::detail::MapRules & rules )
    {
        switch ( rules.loss ) {
        case Maps::FileInfo::LOSS_EVERYTHING:
            return "Lose all towns and heroes";
        case Maps::FileInfo::LOSS_TOWN:
            return "Lose the town at " + position( rules.lossX, rules.lossY );
        case Maps::FileInfo::LOSS_HERO:
            return "Lose the hero at " + position( rules.lossX, rules.lossY );
        case Maps::FileInfo::LOSS_OUT_OF_TIME:
            return "Do not win within " + std::to_string( rules.lossDays ) + " days";
        default:
            return "Unknown";
        }
    }
}

namespace h2::detail
{
    std::string colorName( const int color )
    {
        constexpr std::array<const char *, colorCount> names = { "Blue", "Green", "Red", "Yellow", "Orange", "Purple" };
        return color >= 0 && color < colorCount ? names[static_cast<size_t>( color )] : "None";
    }

    std::vector<Property> describeRules( const MapRules & rules, const int mapSize )
    {
        constexpr std::array<const char *, 5> difficulties = { "Easy", "Normal", "Hard", "Expert", "Impossible" };

        std::vector<std::string> players;
        for ( int i = 0; i < colorCount; ++i ) {
            if ( ( rules.colors >> i & 1 ) == 0 ) {
                continue;
            }
            const bool isHuman = ( rules.humanColors >> i & 1 ) != 0;
            const bool isComputer = ( rules.computerColors >> i & 1 ) != 0;
            players.push_back( colorName( i ) + ": " + raceTitle( rules.races[static_cast<size_t>( i )] ) + ", "
                               + ( isHuman ? ( isComputer ? "human or computer" : "human" ) : "computer" ) );
        }

        std::vector<Property> result = { { "Format", rules.format }, { "Size", mapSize } };
        const bool isKnown = rules.difficulty >= 0 && static_cast<size_t>( rules.difficulty ) < difficulties.size();
        result.push_back( { "Difficulty", std::string( isKnown ? difficulties[static_cast<size_t>( rules.difficulty )] : "Unknown" ) } );
        addList( result, "Players", std::move( players ) );
        result.push_back( { "Victory", describeVictory( rules ) } );
        result.push_back( { "Defeat", describeLoss( rules ) } );
        return result;
    }

    std::vector<std::string> describeResources( const int wood, const int mercury, const int ore, const int sulfur, const int crystal, const int gems,
                                                const int gold )
    {
        std::vector<std::string> result;
        const std::array<std::pair<int, const char *>, 7> amounts
            = { { { gold, "gold" }, { wood, "wood" }, { mercury, "mercury" }, { ore, "ore" }, { sulfur, "sulfur" }, { crystal, "crystal" }, { gems, "gems" } } };
        for ( const auto & [amount, name] : amounts ) {
            if ( amount != 0 ) {
                result.push_back( std::to_string( amount ) + " " + name );
            }
        }
        return result;
    }

    std::string describeTroop( const int monsterId, const int count )
    {
        const Monster monster( monsterId );
        if ( monsterId <= Monster::UNKNOWN || !monster.isValid() || count <= 0 ) {
            return {};
        }
        return std::to_string( count ) + " " + ( count == 1 ? monster.GetName() : monster.GetMultiName() );
    }

    std::string describeEventDay( const int first, const int period )
    {
        std::string text = "Day " + std::to_string( first );
        if ( period == 1 ) {
            text += " and every day after";
        }
        else if ( period > 1 ) {
            text += " and every " + std::to_string( period ) + " days after";
        }
        return text;
    }

    void addText( std::vector<Property> & properties, const char * name, std::string text )
    {
        if ( !text.empty() ) {
            properties.push_back( { name, std::move( text ) } );
        }
    }

    void addList( std::vector<Property> & properties, const char * name, std::vector<std::string> list )
    {
        list.erase( std::remove( list.begin(), list.end(), std::string{} ), list.end() );
        if ( !list.empty() ) {
            properties.push_back( { name, std::move( list ) } );
        }
    }

    std::string toUtf8( const std::string_view windows1252 )
    {
        // The rest of the character set is the same as in Unicode.
        constexpr std::array<uint16_t, 32> from128 = { 0x20AC, 0x81,   0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                                       0x2039, 0x0152, 0x8D,   0x017D, 0x8F,   0x90,   0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
                                                       0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D,   0x017E, 0x0178 };
        std::string result;
        for ( const char c : windows1252 ) {
            const auto byte = static_cast<uint8_t>( c );
            const unsigned code = byte >= 128 && byte < 160 ? from128[byte - 128U] : byte;
            if ( code < 0x80 ) {
                result += c;
            }
            else if ( code < 0x800 ) {
                result += static_cast<char>( 0xC0 | code >> 6 );
                result += static_cast<char>( 0x80 | ( code & 0x3F ) );
            }
            else {
                result += static_cast<char>( 0xE0 | code >> 12 );
                result += static_cast<char>( 0x80 | ( code >> 6 & 0x3F ) );
                result += static_cast<char>( 0x80 | ( code & 0x3F ) );
            }
        }
        return result;
    }
}
