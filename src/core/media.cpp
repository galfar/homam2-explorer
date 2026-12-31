#include "h2core/media.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <set>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "asset_builder.h"
#include "cd_image.h"
#include "files.h"
#include "h2core/unit.h"
#include "m82.h"
#include "mus.h"
#include "spell.h"
#include "text.h"
#include "xmi.h"

namespace fs = std::filesystem;

namespace
{
    using namespace h2;
    using detail::equalsIgnoreCase;

    constexpr std::array<const char *, 3> kindNames = { "sound", "music", "video" };

    std::string upper( std::string text )
    {
        std::transform( text.begin(), text.end(), text.begin(), []( const unsigned char c ) { return static_cast<char>( std::toupper( c ) ); } );
        return text;
    }

    bool startsWith( const std::string_view text, const std::string_view prefix )
    {
        return text.substr( 0, prefix.size() ) == prefix;
    }

    bool hasExtension( const std::string_view name, const std::string_view extension )
    {
        return name.size() > extension.size() && equalsIgnoreCase( name.substr( name.size() - extension.size() ), extension );
    }

    // Collects files in groups that keep their order. Empty groups are left out.
    class Catalog
    {
    public:
        Catalog( const MediaKind kind, const std::vector<std::string> & groups )
            : _kind( kind )
        {
            for ( const std::string & title : groups ) {
                _groups.push_back( { title, {} } );
            }
        }

        void add( const std::string & group, MediaFile file )
        {
            file.kind = _kind;
            if ( file.title.empty() ) {
                file.title = file.file;
            }
            const std::string id = std::string( kindNames[static_cast<size_t>( _kind )] ) + '-' + detail::makeId( fs::u8path( file.file ).stem().u8string() );
            file.id = id;
            for ( int number = 2; !_ids.insert( file.id ).second; ++number ) {
                file.id = id + '-' + std::to_string( number );
            }
            auto it = std::find_if( _groups.begin(), _groups.end(), [&group]( const MediaGroup & other ) { return other.title == group; } );
            if ( it == _groups.end() ) {
                it = _groups.insert( _groups.end(), { group, {} } );
            }
            it->files.push_back( std::move( file ) );
        }

        std::vector<MediaGroup> finish( const bool sortByTitle )
        {
            for ( MediaGroup & group : _groups ) {
                if ( sortByTitle ) {
                    std::stable_sort( group.files.begin(), group.files.end(), []( const MediaFile & a, const MediaFile & b ) { return a.title < b.title; } );
                }
            }
            _groups.erase( std::remove_if( _groups.begin(), _groups.end(), []( const MediaGroup & group ) { return group.files.empty(); } ), _groups.end() );
            return std::move( _groups );
        }

    private:
        MediaKind _kind;
        std::vector<MediaGroup> _groups;
        std::set<std::string> _ids;
    };

    MediaFile fromArchive( const AggArchive & archive, const ArchiveEntry & entry, std::string title )
    {
        MediaFile file;
        file.title = std::move( title );
        file.file = entry.name;
        file.path = archive.path();
        file.offset = entry.offset;
        file.size = entry.size;
        return file;
    }

    // Files directly in a folder, sorted by name.
    std::vector<fs::path> listFolder( const fs::path & dir )
    {
        std::vector<fs::path> files;
        if ( dir.empty() ) {
            return files;
        }
        std::error_code ec;
        for ( fs::directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) ) {
            files.push_back( it->path() );
        }
        std::sort( files.begin(), files.end(),
                   []( const fs::path & a, const fs::path & b ) { return detail::toLower( a.filename().u8string() ) < detail::toLower( b.filename().u8string() ); } );
        return files;
    }

    struct SoundTitle
    {
        std::string group;
        std::string title;
    };

    // What each sound is for, by upper case file name. Units and spells come from the tables of fheroes2.
    std::map<std::string, SoundTitle> soundTitles()
    {
        std::map<std::string, SoundTitle> titles;
        const auto add = [&titles]( const std::string & file, const char * group, const std::string & title ) {
            if ( !file.empty() ) {
                const auto [it, isNew] = titles.try_emplace( upper( file ), SoundTitle{ group, title } );
                // Several units or spells can share a sound. Upgraded units come right after the basic ones.
                if ( !isNew && it->second.group == group && it->second.title.find( title ) == std::string::npos && it->second.title.size() < 60 ) {
                    it->second.title += " / " + title;
                }
            }
        };

        for ( const Unit & unit : units() ) {
            const UnitSounds & sounds = unit.sounds;
            for ( const auto & [file, name] : { std::pair{ sounds.attack, "attack" }, std::pair{ sounds.death, "death" }, std::pair{ sounds.movement, "movement" },
                                                std::pair{ sounds.wince, "wince" }, std::pair{ sounds.shot, "shot" }, std::pair{ sounds.takeoff, "takeoff" },
                                                std::pair{ sounds.landing, "landing" }, std::pair{ sounds.explosion, "explosion" } } ) {
                add( file, "Units", unit.name + ": " + name );
            }
        }
        for ( int id = Spell::NONE + 1; id < Spell::SPELL_COUNT; ++id ) {
            if ( const int sound = M82::FromSpell( id ); sound != M82::UNKNOWN ) {
                add( M82::GetString( sound ), "Spells", Spell( id ).GetName() );
            }
        }
        return titles;
    }

    std::string soundGroup( const std::string & name )
    {
        for ( const auto & [prefix, group] : { std::pair{ "LOOP", "Places on the map" }, std::pair{ "WSND", "Hero movement" }, std::pair{ "PICKUP", "Adventure" },
                                               std::pair{ "TREASURE", "Adventure" }, std::pair{ "DIGSOUND", "Adventure" }, std::pair{ "EXPERNCE", "Adventure" },
                                               std::pair{ "NWHEROLV", "Adventure" }, std::pair{ "KILLFADE", "Adventure" }, std::pair{ "H2MINE", "Adventure" },
                                               std::pair{ "BUILDTWN", "Adventure" }, std::pair{ "TELPT", "Adventure" }, std::pair{ "RSBRYFZL", "Battle" },
                                               std::pair{ "CATSND", "Battle" }, std::pair{ "KEEPSHOT", "Battle" }, std::pair{ "DRAWBRG", "Battle" },
                                               std::pair{ "GOODLUCK", "Battle" }, std::pair{ "BADLUCK", "Battle" }, std::pair{ "GOODMRLE", "Battle" },
                                               std::pair{ "BADMRLE", "Battle" }, std::pair{ "PREBATTL", "Battle" } } ) {
            if ( startsWith( name, prefix ) ) {
                return group;
            }
        }
        return "Other";
    }

    std::string trackTitle( const int track )
    {
        // This gives "03 Battle 1", without an extension.
        std::string title = MUS::getFileName( track, MUS::ExternalMusicNamingScheme::MAPPED, "" ).substr( 3 );
        const bool isKnown = !title.empty() && std::isdigit( static_cast<unsigned char>( title.front() ) ) == 0;
        return isKnown ? title : "Unused track " + std::to_string( track );
    }

    // The three ways that music files are named, see MUS::getFileName(). Returns the file name if there is no title.
    std::string musicTitle( const fs::path & path )
    {
        const std::string stem = path.stem().u8string();
        for ( int track = MUS::BATTLE1; track < MUS::UNKNOWN; ++track ) {
            for ( const auto scheme :
                  { MUS::ExternalMusicNamingScheme::DOS_VERSION, MUS::ExternalMusicNamingScheme::WIN_VERSION, MUS::ExternalMusicNamingScheme::MAPPED } ) {
                if ( equalsIgnoreCase( stem, MUS::getFileName( track, scheme, "" ) ) ) {
                    return trackTitle( track );
                }
            }
        }
        return path.filename().u8string();
    }

    void addMusicFolder( Catalog & catalog, const std::string & group, const fs::path & dir )
    {
        for ( const fs::path & path : listFolder( dir ) ) {
            const std::string name = path.filename().u8string();
            if ( hasExtension( name, ".ogg" ) || hasExtension( name, ".mp3" ) || hasExtension( name, ".flac" ) ) {
                MediaFile file;
                file.title = musicTitle( path );
                file.file = name;
                file.path = path;
                catalog.add( group, std::move( file ) );
            }
        }
    }

    // The files have no titles, but their names follow a pattern.
    std::pair<std::string, std::string> describeVideo( const std::string & name )
    {
        const std::string stem = upper( fs::u8path( name ).stem().u8string() );
        for ( const auto & [file, title] :
              { std::pair{ "INTRO", "Introduction" }, std::pair{ "H2INTRO", "Title" }, std::pair{ "H2XINTRO", "Title of The Price of Loyalty" },
                std::pair{ "NWCLOGO", "New World Computing" }, std::pair{ "CYLOGO", "Cyberlore" }, std::pair{ "CREDITS", "Credits" },
                std::pair{ "CYBCREDS", "Credits of The Price of Loyalty" }, std::pair{ "WIN", "Victory" }, std::pair{ "LOSE", "Defeat" },
                std::pair{ "DEFEAT", "Defeat in battle" }, std::pair{ "MM6", "Trailer of Might and Magic VI" }, std::pair{ "EARTH", "Earth" } } ) {
            if ( stem == file ) {
                return { "Introduction and endings", title };
            }
        }
        const auto numbered = [&stem]( const std::string_view prefix ) {
            return startsWith( stem, prefix ) && stem.size() > prefix.size() && std::isdigit( static_cast<unsigned char>( stem[prefix.size()] ) ) != 0;
        };
        const std::string original = "Campaigns of The Succession Wars";
        for ( const auto & [prefix, title] : { std::pair{ "GOOD", "Roland" }, std::pair{ "EVIL", "Archibald" } } ) {
            if ( numbered( prefix ) ) {
                return { original, title + ( ' ' + std::to_string( std::stoi( stem.substr( 4, 2 ) ) ) ) + ( stem.size() > 6 ? " (" + stem + ")" : std::string{} ) };
            }
        }
        for ( const char * file : { "CHOOSE", "CHOOSEW", "LIBRARY", "LIBRARYW", "PRISON", "RBETRAYV", "SBETRAYV" } ) {
            if ( stem == file ) {
                return { original, {} };
            }
        }
        for ( const char * prefix : { "POL", "DES", "WIZ", "VOY", "MIXPOL", "MIXDES", "MIXWIZ", "MIXVOY" } ) {
            if ( numbered( prefix ) ) {
                return { "Campaigns of The Price of Loyalty", {} };
            }
        }
        if ( startsWith( stem, "IVY" ) ) {
            return { "Campaigns of The Price of Loyalty", {} };
        }
        // The CD has a second set for slow computers, with an S in front.
        return { startsWith( stem, "S" ) ? "Small versions" : "Other", {} };
    }
}

namespace h2
{
    std::vector<MediaGroup> soundCatalog( const GameData & data )
    {
        const std::map<std::string, SoundTitle> titles = soundTitles();
        Catalog catalog( MediaKind::Sound, { "Units", "Spells", "Battle", "Adventure", "Hero movement", "Places on the map", "Other" } );
        std::set<std::string> known;
        // Files of the expansion replace those with the same name.
        for ( const AggArchive & archive : data.archives() ) {
            for ( const ArchiveEntry & entry : archive.entries() ) {
                const std::string name = upper( entry.name );
                if ( !hasExtension( name, ".82M" ) || !known.insert( name ).second ) {
                    continue;
                }
                const auto it = titles.find( name );
                catalog.add( it == titles.end() ? soundGroup( name ) : it->second.group, fromArchive( archive, entry, it == titles.end() ? "" : it->second.title ) );
            }
        }
        return catalog.finish( true );
    }

    std::vector<MediaGroup> musicCatalog( const GameData & data, const Variant variant )
    {
        const std::string recorded = "Recorded music";
        const std::string midi = "MIDI, The Succession Wars";
        const std::string expansionMidi = "MIDI, The Price of Loyalty";
        Catalog catalog( MediaKind::Music, { recorded, recorded + ", The Succession Wars", recorded + ", The Price of Loyalty", midi, expansionMidi } );

        const fs::path dir = detail::findChild( data.gameDir(), "music" );
        addMusicFolder( catalog, recorded, dir );
        for ( const fs::path & path : listFolder( dir ) ) {
            std::error_code ec;
            if ( fs::is_directory( path, ec ) ) {
                // GOG has other recordings of some tracks here.
                const std::string name = path.filename().u8string();
                const std::string title = equalsIgnoreCase( name, "sw" ) ? "The Succession Wars" : equalsIgnoreCase( name, "pol" ) ? "The Price of Loyalty" : name;
                addMusicFolder( catalog, recorded + ", " + title, path );
            }
        }

        // The expansion comes first in the list, if it is there.
        for ( size_t i = data.archives().size(); i-- > 0; ) {
            const AggArchive & archive = data.archives()[i];
            const bool isExpansion = i + 1 < data.archives().size();
            // The files are in the order of the expansion there too, and the game plays them like that. fheroes2 assigns them to
            // other castles, because it regards this as a mistake.
            const bool hasOrderOfExpansion = isExpansion || variant == Variant::Original;
            std::map<std::string, std::string> titles;
            for ( int track = MUS::BATTLE1; track < MUS::UNKNOWN; ++track ) {
                if ( const int id = XMI::FromMUS( track, hasOrderOfExpansion ); id != XMI::UNKNOWN ) {
                    std::string & title = titles[XMI::GetString( id )];
                    title += ( title.empty() ? "" : " / " ) + trackTitle( track );
                }
            }
            for ( const ArchiveEntry & entry : archive.entries() ) {
                if ( hasExtension( entry.name, ".XMI" ) ) {
                    const auto it = titles.find( upper( entry.name ) );
                    catalog.add( isExpansion ? expansionMidi : midi, fromArchive( archive, entry, it == titles.end() ? "" : it->second ) );
                }
            }
        }
        return catalog.finish( false );
    }

    std::vector<MediaGroup> videoCatalog( const GameData & data )
    {
        Catalog catalog( MediaKind::Video, { "Introduction and endings", "Campaigns of The Succession Wars", "Campaigns of The Price of Loyalty", "Other", "Small versions" } );
        std::set<std::pair<std::string, uint32_t>> known;
        const auto add = [&]( MediaFile file ) {
            // Some are stored twice. If the size differs, they are not the same.
            if ( known.emplace( upper( file.file ), file.size ).second ) {
                auto [group, title] = describeVideo( file.file );
                file.title = title.empty() ? file.file : title;
                catalog.add( group, std::move( file ) );
            }
        };

        const fs::path heroes2 = detail::findChild( data.gameDir(), "heroes2" );
        for ( const fs::path & dir : { detail::findChild( data.gameDir(), "data" ), detail::findChild( data.gameDir(), "anim" ),
                                       heroes2.empty() ? fs::path{} : detail::findChild( heroes2, "anim" ) } ) {
            for ( const fs::path & path : listFolder( dir ) ) {
                std::error_code ec;
                const auto size = fs::file_size( path, ec );
                if ( !ec && hasExtension( path.filename().u8string(), ".smk" ) ) {
                    MediaFile file;
                    file.file = path.filename().u8string();
                    file.path = path;
                    file.size = static_cast<uint32_t>( size );
                    add( std::move( file ) );
                }
            }
        }

        if ( const fs::path image = detail::findChild( data.gameDir(), "homm2.gog" ); !image.empty() ) {
            try {
                for ( const detail::CdFile & entry : detail::listCdImage( image ) ) {
                    if ( hasExtension( entry.name, ".smk" ) ) {
                        MediaFile file;
                        file.file = entry.name;
                        file.path = image;
                        file.offset = entry.sector;
                        file.size = entry.size;
                        file.isInCdImage = true;
                        add( std::move( file ) );
                    }
                }
            }
            catch ( const std::runtime_error & ) {
                // The videos in folders are still useful.
            }
        }
        return catalog.finish( false );
    }

    const MediaFile * findMedia( const std::vector<MediaGroup> & catalog, const std::string_view name )
    {
        // IDs are unique, titles are the least so.
        for ( const auto & member : { &MediaFile::id, &MediaFile::file, &MediaFile::title } ) {
            for ( const MediaGroup & group : catalog ) {
                for ( const MediaFile & file : group.files ) {
                    if ( equalsIgnoreCase( file.*member, name ) ) {
                        return &file;
                    }
                }
            }
        }
        return nullptr;
    }

    std::vector<uint8_t> readMedia( const MediaFile & file )
    {
        if ( file.isInCdImage ) {
            return detail::readCdImage( file.path, file.offset, file.size );
        }
        if ( file.kind != MediaKind::Video && file.size > 0 ) {
            return detail::readBytes( file.path, file.size, file.offset );
        }
        return detail::readBytes( file.path );
    }

    Sound loadSound( const MediaFile & file )
    {
        // The files have no header, all use the same format.
        return { 22050, readMedia( file ) };
    }
}
