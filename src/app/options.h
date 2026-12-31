#pragma once

#include <filesystem>

#include <QColor>
#include <QString>

#include "export_names.h"
#include "h2export/export_options.h"

// What the user can change in the options dialog.
struct Options
{
    // Of something that fheroes2 corrects.
    enum class Version
    {
        Automatic, // corrected if fheroes2 is installed
        Original,
        Corrected
    };

    static constexpr int minimumSpeed = 25;
    static constexpr int maximumSpeed = 200;
    static constexpr int maximumPauseMs = 5000;

    QString gameFolder;
    QString fheroes2Folder; // empty: found automatically

    Version sprites = Version::Automatic;
    int animationSpeed = 100; // in percent
    bool repeatsAnimations = true; // also those that do not end as they begin, such as attacks
    int pauseMs = 700; // before such an animation starts again

    bool playsSelected = true; // sounds, music and videos
    bool playsNextMusic = false; // when a piece of music ends
    int soundVolume = 100; // in percent, also of videos
    int musicVolume = 100;
    QString soundFont; // for MIDI, empty: found automatically
    Version midiTitles = Version::Automatic; // of the castles in The Succession Wars

    QColor background; // behind single pictures, a checkerboard if invalid
    bool fitsPictures = false;

    ExportNaming exportNaming = ExportNaming::Source;
    bool exportsSheets = false; // of sprites and tiles, units always are
    h2::CellSize sheetCells = h2::CellSize::Original;

    // Reads the settings. Whatever is missing or damaged has its default.
    static Options load();

    // Everything but the game folder, which is only worth remembering once it could be opened.
    void save() const;
    static void saveGameFolder( const QString & dir );
};

std::filesystem::path toPath( const QString & dir );
QString toText( const std::filesystem::path & dir );

// The first folder with files of fheroes2: the game folder, the chosen one if there is any, or those that are found
// automatically. Empty if there is none.
std::filesystem::path findFheroes2( const QString & gameFolder, const QString & chosen );

// The SoundFont in the same folders, otherwise the instruments of the system. Empty if there are none.
std::filesystem::path findSoundFont( const QString & gameFolder, const QString & chosenFheroes2 );
