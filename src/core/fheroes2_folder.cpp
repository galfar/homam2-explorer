#include "h2core/fheroes2_folder.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

#if defined( _WIN32 )
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "files.h"
#include "text.h"

namespace fs = std::filesystem;

namespace
{
    fs::path environment( const char * name )
    {
#if defined( _WIN32 )
        // Paths can have characters that std::getenv() cannot return.
        const std::wstring wideName( name, name + std::char_traits<char>::length( name ) );
        std::wstring value( 32767, L'\0' );
        value.resize( GetEnvironmentVariableW( wideName.c_str(), value.data(), static_cast<DWORD>( value.size() ) ) );
        return value;
#else
        const char * value = std::getenv( name );
        return value == nullptr ? fs::path{} : fs::path{ value };
#endif
    }

    // Read at the start, because h2::GameData sets this variable for the fheroes2 code in this program.
    const fs::path dataFromEnvironment = environment( "FHEROES2_DATA" );

#if defined( _WIN32 )
    // Where the installer has put it.
    void addInstalled( std::vector<fs::path> & dirs )
    {
        constexpr const wchar_t * key = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\fheroes2_is1";
        for ( const HKEY root : { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE } ) {
            for ( const DWORD view : { RRF_SUBKEY_WOW6464KEY, RRF_SUBKEY_WOW6432KEY } ) {
                std::wstring value( 32767, L'\0' );
                auto size = static_cast<DWORD>( value.size() * sizeof( wchar_t ) );
                if ( RegGetValueW( root, key, L"InstallLocation", RRF_RT_REG_SZ | view, nullptr, value.data(), &size ) == ERROR_SUCCESS ) {
                    dirs.emplace_back( value.c_str() );
                }
            }
        }
    }
#endif

    std::vector<fs::path> programDirs()
    {
        std::vector<fs::path> dirs{ dataFromEnvironment };
#if defined( _WIN32 )
        addInstalled( dirs );
#elif defined( __APPLE__ )
        const char * bundle = "Applications/fheroes2.app/Contents/Resources";
        dirs.push_back( fs::path( "/" ) / bundle );
        if ( const fs::path home = environment( "HOME" ); !home.empty() ) {
            dirs.push_back( home / bundle );
        }
        for ( const char * prefix : { "/opt/homebrew", "/usr/local", "/opt/local" } ) {
            dirs.push_back( fs::path( prefix ) / "share/fheroes2" );
        }
#else
        for ( const char * dir : { "/usr/local/share", "/usr/local/share/games", "/usr/share", "/usr/share/games" } ) {
            dirs.push_back( fs::path( dir ) / "fheroes2" );
        }
        const char * flatpak = "flatpak/app/io.github.ihhub.Fheroes2/current/active/files/share/fheroes2";
        if ( const fs::path home = environment( "HOME" ); !home.empty() ) {
            dirs.push_back( home / ".local/share" / flatpak );
        }
        dirs.push_back( fs::path( "/var/lib" ) / flatpak );
#endif
        return dirs;
    }

    // Like GetConfigDirectory() and GetDataDirectory() of fheroes2.
    std::vector<fs::path> userDirs()
    {
        std::vector<fs::path> dirs;
        const fs::path home = environment( "HOME" );
#if defined( _WIN32 )
        if ( const fs::path data = environment( "APPDATA" ); !data.empty() ) {
            dirs.push_back( data / "fheroes2" );
        }
#elif defined( __APPLE__ )
        if ( !home.empty() ) {
            dirs.push_back( home / "Library/Application Support/fheroes2" );
            dirs.push_back( home / "Library/Preferences/fheroes2" );
        }
#else
        const fs::path config = environment( "XDG_CONFIG_HOME" );
        const fs::path data = environment( "XDG_DATA_HOME" );
        if ( !data.empty() || !home.empty() ) {
            dirs.push_back( ( data.empty() ? home / ".local/share" : data ) / "fheroes2" );
        }
        if ( !config.empty() || !home.empty() ) {
            dirs.push_back( ( config.empty() ? home / ".config" : config ) / "fheroes2" );
        }
        if ( !home.empty() ) {
            dirs.push_back( home / ".var/app/io.github.ihhub.Fheroes2/data/fheroes2" );
            dirs.push_back( home / ".var/app/io.github.ihhub.Fheroes2/config/fheroes2" );
        }
#endif
        if ( !home.empty() ) {
            dirs.push_back( home / ".fheroes2" );
        }
        return dirs;
    }

    // The application of macOS has everything in a folder inside of it.
    fs::path contentsOf( const fs::path & dir )
    {
        std::error_code ec;
        const fs::path resources = dir / "Contents" / "Resources";
        return fs::is_directory( resources, ec ) ? resources : dir;
    }
}

namespace h2
{
    std::vector<fs::path> fheroes2Dirs( const fs::path & chosen )
    {
        std::error_code ec;
        std::vector<fs::path> candidates;
        if ( !chosen.empty() && fs::is_directory( chosen, ec ) ) {
            candidates.push_back( contentsOf( chosen ) );
        }
        else {
            candidates = programDirs();
        }
        const std::vector<fs::path> own = userDirs();
        candidates.insert( candidates.end(), own.begin(), own.end() );

        std::vector<fs::path> dirs;
        for ( const fs::path & dir : candidates ) {
            const auto isSame = [&dir]( const fs::path & other ) {
                std::error_code error;
                return fs::equivalent( dir, other, error );
            };
            if ( !dir.empty() && fs::is_directory( dir, ec ) && std::none_of( dirs.begin(), dirs.end(), isSame ) ) {
                dirs.push_back( dir );
            }
        }
        return dirs;
    }

    bool isFheroes2Dir( const fs::path & dir )
    {
        std::error_code ec;
        const fs::path contents = contentsOf( dir );
        if ( fs::exists( contents / "files" / "data" / "resurrection.h2d", ec ) || fs::exists( contents / "h2d" / "resurrection.h2d", ec ) ) {
            return true;
        }
        const fs::path maps = detail::findChild( contents, "maps" );
        if ( maps.empty() ) {
            return false;
        }
        for ( fs::directory_iterator it( maps, ec ), end; !ec && it != end; it.increment( ec ) ) {
            if ( detail::equalsIgnoreCase( it->path().extension().u8string(), ".fh2m" ) ) {
                return true;
            }
        }
        return false;
    }

    fs::path findSoundFont( const std::vector<fs::path> & fheroes2Dirs )
    {
        for ( const fs::path & dir : fheroes2Dirs ) {
            const fs::path contents = contentsOf( dir );
            for ( const fs::path & folder : { contents / "files" / "soundfonts", contents / "soundfonts" } ) {
                std::error_code ec;
                std::vector<fs::path> files;
                for ( fs::directory_iterator it( folder, ec ), end; !ec && it != end; it.increment( ec ) ) {
                    if ( isSoundFont( it->path() ) ) {
                        files.push_back( it->path() );
                    }
                }
                if ( !files.empty() ) {
                    return *std::min_element( files.begin(), files.end() );
                }
            }
        }
        return {};
    }

    bool isSoundFont( const fs::path & file )
    {
        std::array<char, 12> start{};
        std::ifstream stream( file, std::ios::binary );
        stream.read( start.data(), start.size() );
        const std::string_view text( start.data(), start.size() );
        return stream && text.substr( 0, 4 ) == "RIFF" && text.substr( 8 ) == "sfbk";
    }

    bool isGameDir( const fs::path & dir )
    {
        const fs::path data = detail::findChild( dir, "data" );
        return !data.empty() && !detail::findChild( data, "heroes2.agg" ).empty();
    }
}
