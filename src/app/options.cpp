#include "options.h"

#include <algorithm>
#include <vector>

#include <QDir>
#include <QSettings>
#include <QStringList>

#include "h2core/fheroes2_folder.h"
#include "midi_player.h"

namespace
{
    constexpr const char * gameKey = "gameFolder";
    constexpr const char * fheroes2Key = "fheroes2Folder";
    constexpr const char * spritesKey = "units/sprites";
    constexpr const char * speedKey = "units/animationSpeed";
    constexpr const char * repeatKey = "units/repeatAnimations";
    constexpr const char * pauseKey = "units/pauseMs";
    constexpr const char * playSelectedKey = "sound/playSelected";
    constexpr const char * playNextKey = "sound/playNextMusic";
    constexpr const char * soundVolumeKey = "sound/soundVolume";
    constexpr const char * musicVolumeKey = "sound/musicVolume";
    constexpr const char * soundFontKey = "sound/soundFont";
    constexpr const char * midiTitlesKey = "sound/midiTitles";
    constexpr const char * backgroundKey = "display/background";
    constexpr const char * fitKey = "display/fitPictures";

    constexpr const char * namingKey = "export/naming";
    constexpr const char * sheetsKey = "export/spriteSheets";
    constexpr const char * cellsKey = "export/sheetCells";

    // In the order of the enumerations. Anything else means the first one.
    const QStringList namings = { "source", "treePath", "treeFolders" };
    const QStringList cellSizes = { "original", "sameHeight", "sameSize" };

    constexpr const char * original = "original";
    constexpr const char * corrected = "corrected";
    constexpr const char * automatic = "automatic";
    constexpr const char * checkerboard = "checkerboard";

    int readNumber( const QSettings & settings, const char * key, const int minimum, const int standard, const int maximum )
    {
        bool isNumber = false;
        const int number = settings.value( key ).toInt( &isNumber );
        return isNumber ? std::clamp( number, minimum, maximum ) : standard;
    }

    Options::Version readVersion( const QSettings & settings, const char * key )
    {
        const QString text = settings.value( key ).toString();
        return text == original ? Options::Version::Original : text == corrected ? Options::Version::Corrected : Options::Version::Automatic;
    }

    void writeVersion( QSettings & settings, const char * key, const Options::Version version )
    {
        settings.setValue( key, version == Options::Version::Original ? original : version == Options::Version::Corrected ? corrected : automatic );
    }

    template <typename Enum>
    Enum readChoice( const QSettings & settings, const char * key, const QStringList & names )
    {
        return static_cast<Enum>( std::max( 0, static_cast<int>( names.indexOf( settings.value( key ).toString() ) ) ) );
    }

    std::vector<std::filesystem::path> foldersOf( const QString & gameFolder, const QString & chosenFheroes2 )
    {
        std::vector<std::filesystem::path> dirs = h2::fheroes2Dirs( toPath( chosenFheroes2 ) );
        if ( !gameFolder.isEmpty() ) {
            dirs.insert( dirs.begin(), toPath( gameFolder ) );
        }
        return dirs;
    }
}

Options Options::load()
{
    const QSettings settings;
    Options options;
    options.gameFolder = settings.value( gameKey ).toString();
    options.fheroes2Folder = settings.value( fheroes2Key ).toString();

    options.sprites = readVersion( settings, spritesKey );
    options.animationSpeed = readNumber( settings, speedKey, minimumSpeed, options.animationSpeed, maximumSpeed );
    options.repeatsAnimations = settings.value( repeatKey, options.repeatsAnimations ).toBool();
    options.pauseMs = readNumber( settings, pauseKey, 0, options.pauseMs, maximumPauseMs );

    options.playsSelected = settings.value( playSelectedKey, options.playsSelected ).toBool();
    options.playsNextMusic = settings.value( playNextKey, options.playsNextMusic ).toBool();
    options.soundVolume = readNumber( settings, soundVolumeKey, 0, options.soundVolume, 100 );
    options.musicVolume = readNumber( settings, musicVolumeKey, 0, options.musicVolume, 100 );
    options.soundFont = settings.value( soundFontKey ).toString();
    options.midiTitles = readVersion( settings, midiTitlesKey );

    // Only the form that save() writes, every other text means the checkerboard.
    if ( const QString color = settings.value( backgroundKey ).toString(); color.startsWith( '#' ) ) {
        options.background = QColor( color );
    }
    options.fitsPictures = settings.value( fitKey, options.fitsPictures ).toBool();

    options.exportNaming = readChoice<ExportNaming>( settings, namingKey, namings );
    options.exportsSheets = settings.value( sheetsKey, options.exportsSheets ).toBool();
    options.sheetCells = readChoice<h2::CellSize>( settings, cellsKey, cellSizes );
    return options;
}

void Options::save() const
{
    QSettings settings;
    settings.setValue( fheroes2Key, fheroes2Folder );
    writeVersion( settings, spritesKey, sprites );
    settings.setValue( speedKey, animationSpeed );
    settings.setValue( repeatKey, repeatsAnimations );
    settings.setValue( pauseKey, pauseMs );
    settings.setValue( playSelectedKey, playsSelected );
    settings.setValue( playNextKey, playsNextMusic );
    settings.setValue( soundVolumeKey, soundVolume );
    settings.setValue( musicVolumeKey, musicVolume );
    settings.setValue( soundFontKey, soundFont );
    writeVersion( settings, midiTitlesKey, midiTitles );
    settings.setValue( backgroundKey, background.isValid() ? background.name() : QString( checkerboard ) );
    settings.setValue( fitKey, fitsPictures );
    settings.setValue( namingKey, namings.at( static_cast<int>( exportNaming ) ) );
    settings.setValue( sheetsKey, exportsSheets );
    settings.setValue( cellsKey, cellSizes.at( static_cast<int>( sheetCells ) ) );
}

void Options::saveGameFolder( const QString & dir )
{
    QSettings().setValue( gameKey, dir );
}

std::filesystem::path toPath( const QString & dir )
{
    return std::filesystem::u8path( dir.toStdString() );
}

QString toText( const std::filesystem::path & dir )
{
    return QDir::toNativeSeparators( QString::fromStdString( dir.u8string() ) );
}

std::filesystem::path findFheroes2( const QString & gameFolder, const QString & chosen )
{
    const std::vector<std::filesystem::path> dirs = foldersOf( gameFolder, chosen );
    const auto found = std::find_if( dirs.begin(), dirs.end(), h2::isFheroes2Dir );
    return found == dirs.end() ? std::filesystem::path{} : *found;
}

std::filesystem::path findSoundFont( const QString & gameFolder, const QString & chosenFheroes2 )
{
    const std::filesystem::path soundFont = h2::findSoundFont( foldersOf( gameFolder, chosenFheroes2 ) );
    return soundFont.empty() ? MidiPlayer::systemSoundFont() : soundFont;
}
