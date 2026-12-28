#pragma once

#include <string>
#include <vector>

#include "h2core/game_data.h"

namespace h2
{
    // Something to play: frames of a unit's sprites with everything needed to show them.
    struct Sequence
    {
        std::string title; // for example "Attack up"
        std::vector<int> frames;
        std::vector<int> shiftX; // see Animation::shiftX, but never empty
        int frameMs = 0; // how long to show each frame
        bool loops = false; // whether the end continues smoothly with the start
    };

    struct UnitSequences
    {
        // What a player sees in battle, for example an attack and the return from it in one go.
        std::vector<Sequence> actions;

        // The animations one by one, as they are stored in the game files.
        std::vector<Sequence> parts;
    };

    // Timing is close to that of fheroes2 at its default battle speed, but movement is slower.
    UnitSequences unitSequences( const UnitAnimations & animations );
}
