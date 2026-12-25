#include "spell.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "asset_builder.h"
#include "h2core/asset.h"
#include "h2core/unit.h"
#include "race.h"
#include "spell_info.h"

namespace
{
    constexpr const char * iconFile = "SPELLS.ICN";

    // fheroes2 draws icons of its own for the mass spells. The game shows the icon of the normal spell.
    int originalIcon( const Spell & spell )
    {
        switch ( spell.GetID() ) {
        case Spell::MASSCURE:
            return static_cast<int>( Spell( Spell::CURE ).IndexSprite() );
        case Spell::MASSHASTE:
            return static_cast<int>( Spell( Spell::HASTE ).IndexSprite() );
        case Spell::MASSSLOW:
            return static_cast<int>( Spell( Spell::SLOW ).IndexSprite() );
        case Spell::MASSBLESS:
            return static_cast<int>( Spell( Spell::BLESS ).IndexSprite() );
        case Spell::MASSCURSE:
            return static_cast<int>( Spell( Spell::CURSE ).IndexSprite() );
        case Spell::MASSSHIELD:
            return static_cast<int>( Spell( Spell::SHIELD ).IndexSprite() );
        case Spell::MASSDISPEL:
            return static_cast<int>( Spell( Spell::DISPEL ).IndexSprite() );
        default:
            return static_cast<int>( spell.IndexSprite() );
        }
    }

    // Races whose mage guilds can offer the spell.
    std::vector<std::string> guildsWith( const Spell & spell )
    {
        std::vector<std::string> result;
        for ( const auto & [engineRace, race] :
              { std::pair{ Race::KNGT, h2::Race::Knight }, std::pair{ Race::BARB, h2::Race::Barbarian }, std::pair{ Race::SORC, h2::Race::Sorceress },
                std::pair{ Race::WRLK, h2::Race::Warlock }, std::pair{ Race::WZRD, h2::Race::Wizard }, std::pair{ Race::NECR, h2::Race::Necromancer } } ) {
            if ( spell.weightForRace( engineRace ) > 0 ) {
                result.emplace_back( h2::raceName( race ) );
            }
        }
        return result;
    }

    h2::Asset convertSpell( const Spell & spell )
    {
        h2::Asset asset;
        asset.name = spell.GetName();
        asset.id = h2::detail::makeId( asset.name );
        asset.description = fheroes2::getSpellDescription( spell, nullptr );
        asset.properties = { { "Level", spell.Level() },
                             { "Used", spell.isCombat() ? "in battle" : "on the adventure map" },
                             { "Spell points", static_cast<int>( spell.spellPoints() ) } };

        const auto addNumber = [&asset]( const char * name, const uint32_t value ) {
            if ( value > 0 ) {
                asset.properties.push_back( { name, static_cast<int>( value ) } );
            }
        };
        addNumber( "Movement points", spell.movePoints() );
        addNumber( "Damage per spell power", spell.Damage() );
        addNumber( "Hit points restored per spell power", spell.Restore() );
        addNumber( "Hit points resurrected per spell power", spell.Resurrect() );
        asset.properties.push_back( { "Mage guilds", guildsWith( spell ) } );

        asset.pictures = { { "icon", h2::Variant::Original, { { iconFile, originalIcon( spell ) } } } };
        return asset;
    }
}

namespace h2
{
    std::vector<AssetGroup> spellCatalog( const GameData & data )
    {
        std::vector<AssetGroup> groups;
        for ( int level = 1; level <= 5; ++level ) {
            AssetGroup group{ "Level " + std::to_string( level ), {} };
            // The IDs that follow are placeholders and abilities of units.
            for ( int id = Spell::FIREBALL; id < Spell::RANDOM; ++id ) {
                if ( const Spell spell( id ); spell.isLevel( level ) ) {
                    Asset asset = convertSpell( spell );
                    if ( detail::hasFiles( data, asset.pictures.front() ) ) {
                        group.assets.push_back( std::move( asset ) );
                    }
                }
            }
            groups.push_back( std::move( group ) );
        }
        return groups;
    }
}
