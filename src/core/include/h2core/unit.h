#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace h2
{
    enum class Race
    {
        Neutral,
        Knight,
        Barbarian,
        Sorceress,
        Warlock,
        Wizard,
        Necromancer
    };

    // Lower case English name, for example "sorceress".
    std::string_view raceName( Race race );

    struct Cost
    {
        uint32_t gold = 0;
        uint32_t wood = 0;
        uint32_t mercury = 0;
        uint32_t ore = 0;
        uint32_t sulfur = 0;
        uint32_t crystal = 0;
        uint32_t gems = 0;
    };

    // Names of 82M files inside the game archives. Empty if the unit has no such sound.
    struct UnitSounds
    {
        std::string attack;
        std::string death;
        std::string movement;
        std::string wince;
        std::string shot;
        std::string takeoff;
        std::string landing;
        std::string explosion;
    };

    // Values come from the fheroes2 tables, so no game data is needed to read them.
    struct Unit
    {
        std::string id; // for example "grand-elf"
        std::string name;
        std::string pluralName;
        Race race = Race::Neutral;
        uint32_t level = 0;
        uint32_t growth = 0;

        uint32_t attack = 0;
        uint32_t defense = 0;
        uint32_t damageMin = 0;
        uint32_t damageMax = 0;
        uint32_t hp = 0;
        uint32_t speed = 0;
        uint32_t shots = 0;
        Cost cost;
        std::vector<std::string> abilities;

        std::string spriteFile; // ICN
        std::string animationFile; // BIN
        UnitSounds sounds;

        int engineId = 0; // fheroes2 monster ID, opaque to callers
    };

    // All playable units, in the fheroes2 order.
    const std::vector<Unit> & units();

    // Finds a unit by ID or name, ignoring case. Returns nullptr if there is none.
    const Unit * findUnit( std::string_view idOrName );
}
