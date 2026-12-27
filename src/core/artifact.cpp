#include "artifact.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "artifact_info.h"
#include "asset_builder.h"
#include "h2core/asset.h"
#include "map_object.h"
#include "map_object_info.h"

namespace
{
    constexpr std::array<const char *, 7> groupTitles = { "Ultimate", "Major", "Minor", "Treasure", "Special", "Price of Loyalty", "Added by fheroes2" };

    bool isFromFheroes2( const Artifact & artifact )
    {
        return artifact.Level() == Artifact::ART_TYPE_RESURRECTION;
    }

    size_t groupOf( const Artifact & artifact )
    {
        const int level = artifact.Level();
        if ( ( level & Artifact::ART_LOYALTY ) != 0 ) {
            return 5;
        }
        switch ( level ) {
        case Artifact::ART_ULTIMATE:
            return 0;
        case Artifact::ART_LEVEL_MAJOR:
            return 1;
        case Artifact::ART_LEVEL_MINOR:
            return 2;
        case Artifact::ART_LEVEL_TREASURE:
            return 3;
        case Artifact::ART_TYPE_RESURRECTION:
            return 6;
        default:
            return 4;
        }
    }

    const char * className( const int level )
    {
        if ( ( level & Artifact::ART_ULTIMATE ) != 0 ) {
            return "ultimate";
        }
        if ( ( level & Artifact::ART_LEVEL_MAJOR ) != 0 ) {
            return "major";
        }
        if ( ( level & Artifact::ART_LEVEL_MINOR ) != 0 ) {
            return "minor";
        }
        if ( ( level & Artifact::ART_LEVEL_TREASURE ) != 0 ) {
            return "treasure";
        }
        return "special";
    }

    h2::Asset convertArtifact( const Artifact & artifact )
    {
        // For artifacts of the expansion, Level() depends on the map that is played.
        const bool isExpansion = fheroes2::isPriceOfLoyaltyArtifact( artifact.GetID() );
        const bool isNew = isFromFheroes2( artifact );

        h2::Asset asset;
        asset.name = artifact.GetName();
        asset.id = h2::detail::makeId( asset.name );
        asset.description = artifact.GetDescription();
        asset.properties = { { "Class", className( isExpansion ? artifact.LoyaltyLevel() : artifact.Level() ) },
                             { "Cursed", artifact.containsCurses() ? "yes" : "no" },
                             { "Game", isNew ? "fheroes2" : isExpansion ? "The Price of Loyalty" : "The Succession Wars" } };
        // Some artifacts are never found on the map.
        if ( const char * text = fheroes2::getArtifactData( artifact.GetID() ).untranslatedDiscoveryEventDescription; text != nullptr && *text != '\0' ) {
            asset.properties.push_back( { "When found", text } );
        }

        // The original icon files do not have what fheroes2 has added.
        const h2::Variant variant = isNew ? h2::Variant::Fheroes2 : h2::Variant::Original;
        asset.pictures = { { "icon", variant, { { "ARTIFACT.ICN", static_cast<int>( artifact.IndexSprite64() ) } } },
                           { "small-icon", variant, { { "ARTFX.ICN", static_cast<int>( artifact.IndexSprite32() ) } } } };
        for ( const Maps::ObjectInfo & object : Maps::getObjectsByGroup( Maps::ObjectGroup::ADVENTURE_ARTIFACTS ) ) {
            if ( object.metadata[0] == static_cast<uint32_t>( artifact.GetID() ) ) {
                asset.pictures.push_back( h2::detail::objectPicture( object ) );
            }
        }
        return asset;
    }
}

namespace h2
{
    std::vector<AssetGroup> artifactCatalog( const GameData & data )
    {
        std::vector<AssetGroup> groups;
        for ( const char * title : groupTitles ) {
            groups.push_back( { title, {} } );
        }
        detail::AdditionFinder additions( data );
        for ( int id = Artifact::UNKNOWN + 1; id < Artifact::ARTIFACT_COUNT; ++id ) {
            const Artifact artifact( id );
            // fheroes2 adds its icons only to the icon files of the expansion.
            const bool needsExpansion = fheroes2::isPriceOfLoyaltyArtifact( id ) || isFromFheroes2( artifact );
            if ( artifact.isValid() && ( data.hasPriceOfLoyalty() || !needsExpansion ) ) {
                Asset asset = convertArtifact( artifact );
                if ( const detail::Additions found = additions.find( asset ); found != detail::Additions::None ) {
                    asset.properties.insert( asset.properties.begin(), found == detail::Additions::All ? detail::newKind() : detail::someNewImages() );
                }
                groups[groupOf( artifact )].assets.push_back( std::move( asset ) );
            }
        }
        groups.erase( std::remove_if( groups.begin(), groups.end(), []( const AssetGroup & group ) { return group.assets.empty(); } ), groups.end() );
        return groups;
    }
}
