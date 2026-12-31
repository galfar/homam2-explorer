#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "h2core/game_data.h"
#include "h2core/image.h"

namespace h2
{
    enum class MediaKind
    {
        Sound,
        Music,
        Video
    };

    // A sound, a piece of music or a video, and where it is stored.
    struct MediaFile
    {
        MediaKind kind = MediaKind::Sound;
        std::string id; // unique among all media, for example "sound-phoeattk"
        std::string title; // for example "Phoenix: attack"; the same as 'file' if nothing better is known
        std::string file; // the original name, for example "PHOEATTK.82M"

        std::filesystem::path path; // the file itself, or the archive or CD image that contains it
        // Where it is inside of an archive or CD image.
        uint64_t offset = 0;
        uint32_t size = 0;
        // CD images are made of sectors, 'offset' is the number of the first one then.
        bool isInCdImage = false;
    };

    struct MediaGroup
    {
        std::string title;
        std::vector<MediaFile> files;
    };

    // The sounds in the archives.
    std::vector<MediaGroup> soundCatalog( const GameData & data );

    // Recorded music in the MUSIC folder, and the MIDI music in the archives. The variant decides about the titles of the
    // castles' MIDI music in The Succession Wars: where the game plays it, or where fheroes2 does.
    std::vector<MediaGroup> musicCatalog( const GameData & data, Variant variant = Variant::Original );

    // Videos in the DATA and ANIM folders, and in the CD image that the GOG release comes with.
    std::vector<MediaGroup> videoCatalog( const GameData & data );

    // Finds a file by ID, file name or title, ignoring case. Returns nullptr if there is none.
    const MediaFile * findMedia( const std::vector<MediaGroup> & catalog, std::string_view name );

    // The bytes as they are stored. Throws std::runtime_error if they cannot be read.
    std::vector<uint8_t> readMedia( const MediaFile & file );

    Sound loadSound( const MediaFile & file );

    struct Music
    {
        std::string extension; // ".mid", ".ogg", ".mp3" or ".flac"
        std::vector<uint8_t> bytes; // a complete file of that format
        double seconds = 0; // 0 if unknown, as for MP3
    };

    // Converts the game's own XMI format to MIDI.
    Music loadMusic( const MediaFile & file );

    // MIDI files count time in ticks, whose length can change on the way. Converts a time since the start of a file with one
    // track, such as those of loadMusic(), to ticks. The end counts for any later time.
    int midiTicks( const std::vector<uint8_t> & midi, double seconds );

    // Decodes a video frame by frame.
    class Video
    {
    public:
        // Reads an SMK file. Leaving out the sound saves time, because it is spread over the whole file.
        // This and seek() throw std::runtime_error if the video is damaged.
        explicit Video( const std::vector<uint8_t> & bytes, bool withSound = true );
        ~Video();

        Video( const Video & ) = delete;
        Video & operator=( const Video & ) = delete;

        int width() const;
        int height() const;

        // The narration of the campaigns is stored as videos with tiny black pictures, one per second.
        bool isSoundOnly() const;

        int frameCount() const;
        double framesPerSecond() const;

        // The soundtrack. It has no samples if the video is silent.
        const Sound & sound() const;

        // Number of the current frame, starting with 0.
        int position() const;

        // Goes to a frame. Backward it has to start from the first one again, which can take a while.
        void seek( int frame );

        // The current frame. Each one can have a palette of its own.
        Image image() const;
        Palette palette() const;

    private:
        struct Contents;
        std::unique_ptr<Contents> _contents;
    };
}
