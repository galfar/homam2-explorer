#pragma once

#include <iostream>

// Minimal checks that also work in release builds, unlike assert().
inline int failures = 0;

#define CHECK( condition )                                                                                                                                               \
    do {                                                                                                                                                                 \
        if ( !( condition ) ) {                                                                                                                                          \
            std::cerr << __FILE__ << ':' << __LINE__ << ": failed: " #condition "\n";                                                                                    \
            ++failures;                                                                                                                                                  \
        }                                                                                                                                                                \
    } while ( false )

#define CHECK_THROWS( expression )                                                                                                                                       \
    do {                                                                                                                                                                 \
        bool thrown = false;                                                                                                                                             \
        try {                                                                                                                                                            \
            expression;                                                                                                                                                  \
        }                                                                                                                                                                \
        catch ( const std::exception & ) {                                                                                                                               \
            thrown = true;                                                                                                                                               \
        }                                                                                                                                                                \
        CHECK( thrown && #expression );                                                                                                                                  \
    } while ( false )
