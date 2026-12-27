#pragma once

#include <QMessageLogger>

// For functions that log on behalf of their caller, whose place in the code they get.
// Release builds leave it out, as for all other messages.
#ifdef QT_NO_DEBUG
#define H2_LOGGER( file, line, category ) ( static_cast<void>( file ), static_cast<void>( line ), QMessageLogger( nullptr, 0, nullptr, category ) )
#else
#define H2_LOGGER( file, line, category ) QMessageLogger( file, line, nullptr, category )
#endif
