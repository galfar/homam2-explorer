#pragma once

#include <filesystem>
#include <string>

// The free demo of the game has only one map, one video and not all artifact pictures. This video exists nowhere else.
inline bool isDemo( const std::filesystem::path & gameDir )
{
    return std::filesystem::exists( gameDir / "DATA" / "H2OFFER.SMK" );
}

// Whether something is missing because the game folder has the demo or lacks the expansion.
// 'message' starts with the name of the image file.
inline bool isMissingAsExpected( const std::string & message, const bool isDemo, const bool hasExpansion )
{
    return ( isDemo && message.rfind( "OBJNARTI.ICN: there is no frame", 0 ) == 0 ) || ( !hasExpansion && message.rfind( "X_LOC", 0 ) == 0 );
}
