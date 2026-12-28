#include "h2core/sequence.h"

#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace
{
    constexpr int defaultFrameMs = 120;
    constexpr int idleFrameMs = 160;

    // How many times slower than in the game units move. At the speed of the game the frames
    // change about twice as fast as those of an attack, too fast to see them well.
    constexpr double moveSlowdown = 1.5;

    const h2::Animation * find( const h2::UnitAnimations & animations, const std::string_view name )
    {
        const auto it = std::find_if( animations.animations.begin(), animations.animations.end(), [name]( const h2::Animation & a ) { return a.name == name; } );
        return it == animations.animations.end() ? nullptr : &*it;
    }

    // Joins those of the named animations that the unit has.
    h2::Sequence join( const h2::UnitAnimations & animations, std::string title, const std::initializer_list<std::string_view> names )
    {
        h2::Sequence result;
        result.title = std::move( title );
        result.frameMs = defaultFrameMs;
        for ( const std::string_view name : names ) {
            if ( const h2::Animation * animation = find( animations, name ) ) {
                result.frames.insert( result.frames.end(), animation->frames.begin(), animation->frames.end() );
                result.shiftX.insert( result.shiftX.end(), animation->shiftX.begin(), animation->shiftX.end() );
                result.shiftX.resize( result.frames.size(), 0 );
            }
        }
        return result;
    }

    bool startsWith( const std::string_view text, const std::string_view prefix )
    {
        return text.substr( 0, prefix.size() ) == prefix;
    }

    // The game files give the time for a whole move or shot.
    int divideTime( const uint32_t totalMs, const size_t frameCount )
    {
        if ( totalMs == 0 || frameCount == 0 ) {
            return defaultFrameMs;
        }
        return static_cast<int>( std::clamp<size_t>( totalMs / frameCount, 20, 1000 ) );
    }
}

namespace h2
{
    UnitSequences unitSequences( const UnitAnimations & animations )
    {
        UnitSequences result;

        const auto add = [&result]( Sequence sequence ) {
            if ( !sequence.frames.empty() ) {
                result.actions.push_back( std::move( sequence ) );
            }
        };

        Sequence stand = join( animations, "Stand", { "static" } );
        stand.loops = true;
        add( std::move( stand ) );

        Sequence move = join( animations, "Move", { "move-tile-start", "move", "move-tile-end" } );
        // All movement of a unit has the same pace. The game fits "move-one" into the time of one tile too,
        // but for flying units it also has the take-off and landing, so its frames would only flash by.
        const int moveFrameMs = divideTime( static_cast<uint32_t>( animations.moveSpeed * moveSlowdown ), move.frames.size() );
        move.frameMs = moveFrameMs;
        move.loops = true;
        add( std::move( move ) );

        // Liches have no animation of their own for this.
        Sequence moveOne = find( animations, "move-one" ) != nullptr ? join( animations, "Move one tile", { "move-one" } )
                                                                    : join( animations, "Move one tile", { "move-start", "move", "move-stop" } );
        moveOne.frameMs = moveFrameMs;
        add( std::move( moveOne ) );

        add( join( animations, "Attack up", { "attack-top", "attack-top-end" } ) );
        add( join( animations, "Attack", { "attack-front", "attack-front-end" } ) );
        add( join( animations, "Attack down", { "attack-bottom", "attack-bottom-end" } ) );
        add( join( animations, "Two-tile attack up", { "breath-top", "breath-top-end" } ) );
        add( join( animations, "Two-tile attack", { "breath-front", "breath-front-end" } ) );
        add( join( animations, "Two-tile attack down", { "breath-bottom", "breath-bottom-end" } ) );

        const auto addShot = [&]( std::string title, const std::string_view start, const std::string_view end ) {
            Sequence shot = join( animations, std::move( title ), { start, end } );
            if ( const Animation * first = find( animations, start ) ) {
                shot.frameMs = divideTime( animations.shootSpeed, first->frames.size() );
            }
            add( std::move( shot ) );
        };
        addShot( "Shoot up", "shoot-top", "shoot-top-end" );
        addShot( "Shoot", "shoot-front", "shoot-front-end" );
        addShot( "Shoot down", "shoot-bottom", "shoot-bottom-end" );

        add( join( animations, "Take damage", { "wince", "wince-end" } ) );
        add( join( animations, "Die", { "death" } ) );

        for ( const Animation & animation : animations.animations ) {
            Sequence part = join( animations, animation.name, { animation.name } );
            if ( startsWith( animation.name, "idle" ) ) {
                part.frameMs = idleFrameMs;
                Sequence idle = part;
                idle.title = "Idle " + animation.name.substr( animation.name.size() - 1 );
                add( std::move( idle ) );
            }
            else if ( startsWith( animation.name, "move" ) ) {
                part.frameMs = moveFrameMs;
            }
            else if ( startsWith( animation.name, "shoot" ) ) {
                part.frameMs = divideTime( animations.shootSpeed, part.frames.size() );
            }
            result.parts.push_back( std::move( part ) );
        }
        return result;
    }
}
