#pragma once

#include <cmath>

// What samples are multiplied with. Ears notice ratios, so equal steps in percent have to be, too. The curve is that of
// fheroes2, except that 100% leaves everything as it is.
inline float volumeFactor( const int percent )
{
    return static_cast<float>( ( std::pow( 11.0, percent / 100.0 ) - 1 ) / 10 );
}
