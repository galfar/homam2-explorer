#pragma once

#include <filesystem>
#include <vector>

namespace h2
{
    // The existing folders in which an installed fheroes2 would look for its files and those of the game: the one of the
    // program, then the user's own ones, where its map editor saves. It never says where they are, so this tries the places
    // that its installers, packages and scripts use. If 'chosen' exists, it replaces the search for the program.
    // Not all of them must have something to offer.
    std::vector<std::filesystem::path> fheroes2Dirs( const std::filesystem::path & chosen = {} );

    // Whether a folder has maps in the format of fheroes2, or its images. On macOS it can also be the application.
    bool isFheroes2Dir( const std::filesystem::path & dir );

    // The SoundFont that fheroes2 plays the music of the game with, from the first of these folders that has one.
    // Empty if there is none.
    std::filesystem::path findSoundFont( const std::vector<std::filesystem::path> & fheroes2Dirs );

    // Whether a file is a SoundFont, also one with compressed samples (SF3). Only looks at its beginning.
    bool isSoundFont( const std::filesystem::path & file );

    // Whether a folder has the main archive of the game. The scripts of fheroes2 copy it to one of the folders above.
    bool isGameDir( const std::filesystem::path & dir );
}
