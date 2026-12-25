#include "h2core/unit.h"

#include <algorithm>

#include "icn.h"
#include "m82.h"
#include "monster.h"
#include "monster_info.h"
#include "race.h"
#include "text.h"

namespace
{
    h2::Race convertRace( const uint32_t race )
    {
        switch ( race ) {
        case ::Race::KNGT:
            return h2::Race::Knight;
        case ::Race::BARB:
            return h2::Race::Barbarian;
        case ::Race::SORC:
            return h2::Race::Sorceress;
        case ::Race::WRLK:
            return h2::Race::Warlock;
        case ::Race::WZRD:
            return h2::Race::Wizard;
        case ::Race::NECR:
            return h2::Race::Necromancer;
        default:
            return h2::Race::Neutral;
        }
    }

    std::string soundFile( const int soundId )
    {
        return soundId == M82::UNKNOWN ? std::string{} : std::string{ M82::GetString( soundId ) };
    }

    h2::Unit convertUnit( const int monsterId )
    {
        const fheroes2::MonsterData & data = fheroes2::getMonsterData( monsterId );
        const fheroes2::MonsterGeneralStats & general = data.generalStats;
        const fheroes2::MonsterBattleStats & battle = data.battleStats;
        const fheroes2::MonsterSound & sounds = data.sounds;

        h2::Unit unit;
        unit.engineId = monsterId;
        unit.name = general.untranslatedName;
        unit.pluralName = general.untranslatedPluralName;
        unit.id = h2::detail::toLower( unit.name );
        std::replace( unit.id.begin(), unit.id.end(), ' ', '-' );

        unit.race = convertRace( general.race );
        unit.level = general.level;
        unit.growth = general.baseGrowth;

        unit.attack = battle.attack;
        unit.defense = battle.defense;
        unit.damageMin = battle.damageMin;
        unit.damageMax = battle.damageMax;
        unit.hp = battle.hp;
        unit.speed = battle.speed;
        unit.shots = battle.shots;

        const ::Cost & cost = general.cost;
        unit.cost = { cost.gold, cost.wood, cost.mercury, cost.ore, cost.sulfur, cost.crystal, cost.gems };
        unit.abilities = fheroes2::getMonsterPropertiesDescription( monsterId );

        unit.spriteFile = ICN::getIcnFileName( data.icnId );
        unit.animationFile = data.binFileName;
        unit.sounds = { soundFile( sounds.meleeAttack ), soundFile( sounds.death ),   soundFile( sounds.movement ), soundFile( sounds.wince ),
                        soundFile( sounds.rangeAttack ), soundFile( sounds.takeoff ), soundFile( sounds.landing ),  soundFile( sounds.explosion ) };

        return unit;
    }
}

namespace h2
{
    std::string_view raceName( const Race race )
    {
        switch ( race ) {
        case Race::Knight:
            return "knight";
        case Race::Barbarian:
            return "barbarian";
        case Race::Sorceress:
            return "sorceress";
        case Race::Warlock:
            return "warlock";
        case Race::Wizard:
            return "wizard";
        case Race::Necromancer:
            return "necromancer";
        case Race::Neutral:
            break;
        }
        return "neutral";
    }

    const std::vector<Unit> & units()
    {
        static const std::vector<Unit> all = []() {
            std::vector<Unit> result;
            // The IDs after WATER_ELEMENT are placeholders used by the map editor.
            for ( int id = Monster::PEASANT; id <= Monster::WATER_ELEMENT; ++id ) {
                result.push_back( convertUnit( id ) );
            }
            return result;
        }();

        return all;
    }

    const Unit * findUnit( const std::string_view idOrName )
    {
        const std::vector<Unit> & all = units();
        const auto it = std::find_if( all.begin(), all.end(), [idOrName]( const Unit & unit ) {
            return detail::equalsIgnoreCase( unit.id, idOrName ) || detail::equalsIgnoreCase( unit.name, idOrName );
        } );
        return it == all.end() ? nullptr : &*it;
    }
}
