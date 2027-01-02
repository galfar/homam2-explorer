#include "midi_player.h"

#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <string>
#include <utility>

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <fluidsynth.h>

#include "h2core/media.h"
#include "volume.h"

// Qt programs have their own main(), so SDL must not replace it.
#define SDL_MAIN_HANDLED
#include <SDL.h>

namespace
{
    constexpr int sampleRate = 44100;
    constexpr int frameSize = 2 * sizeof( float ); // stereo
    constexpr int fadingFrames = sampleRate;

    // FluidSynth would write to the console, which this program does not have on Windows.
    void logMessage( const int level, const char * message, void * /* unused */ )
    {
        if ( level <= FLUID_WARN ) {
            qInfo().noquote() << "FluidSynth:" << message;
        }
    }

    void setLogging()
    {
        static const bool isSet = []() {
            for ( int level = 0; level < LAST_LOG_LEVEL; ++level ) {
                fluid_set_log_function( level, logMessage, nullptr );
            }
            return true;
        }();
        Q_UNUSED( isSet );
    }

    template <auto function>
    struct Deleter
    {
        template <typename T>
        void operator()( T * object ) const
        {
            function( object );
        }
    };

    using Settings = std::unique_ptr<fluid_settings_t, Deleter<delete_fluid_settings>>;
}

struct MidiPlayer::Synth
{
    // Each needs the previous one.
    Settings settings{ new_fluid_settings() };
    std::unique_ptr<fluid_synth_t, Deleter<delete_fluid_synth>> synth;
    std::unique_ptr<fluid_player_t, Deleter<delete_fluid_player>> player;

    std::atomic<int> framesAfterEnd{ 0 };
};

MidiPlayer::MidiPlayer() = default;

MidiPlayer::~MidiPlayer()
{
    close();
}

std::filesystem::path MidiPlayer::systemSoundFont()
{
    // The same variable as for SDL_mixer. The AppImage sets it.
    QStringList files = qEnvironmentVariable( "SDL_SOUNDFONTS" ).split( QDir::listSeparator() );
#if defined( Q_OS_WIN )
    files.push_back( qEnvironmentVariable( "SystemRoot" ) + "/System32/drivers/gm.dls" );
#else
#if defined( Q_OS_MACOS )
    // Part of the app in the package.
    files.push_back( QCoreApplication::applicationDirPath() + "/../Resources/soundfonts/fheroes2.sf3" );
#endif
    setLogging();
    const Settings settings( new_fluid_settings() );
    char * standard = nullptr;
    if ( fluid_settings_dupstr( settings.get(), "synth.default-soundfont", &standard ) == FLUID_OK && standard != nullptr ) {
        files.push_back( QString::fromUtf8( standard ) );
        fluid_free( standard );
    }
    files += { "/usr/share/soundfonts/default.sf2", "/usr/share/soundfonts/FluidR3_GM.sf2", "/usr/share/sounds/sf2/default-GM.sf2",
               "/usr/share/sounds/sf2/FluidR3_GM.sf2" };
#endif
    const auto found = std::find_if( files.begin(), files.end(), []( const QString & file ) { return QFileInfo( file ).isFile(); } );
    return found == files.end() ? std::filesystem::path{} : std::filesystem::u8path( found->toStdString() );
}

void MidiPlayer::setSoundFont( const std::filesystem::path & file )
{
    if ( file != _soundFont ) {
        close();
        _synth.reset();
        _soundFont = file;
    }
}

void MidiPlayer::setVolume( const int percent )
{
    _volume = percent;
    if ( _synth ) {
        // The default is much quieter. More than 1 would distort the loudest parts.
        fluid_synth_set_gain( _synth->synth.get(), volumeFactor( percent ) );
    }
}

void MidiPlayer::load()
{
    if ( _synth ) {
        return;
    }
    if ( _soundFont.empty() ) {
        throw std::runtime_error( "MIDI music needs a SoundFont. You can choose one in the options." );
    }
    setLogging();
    auto loaded = std::make_unique<Synth>();
    fluid_settings_setnum( loaded->settings.get(), "synth.sample-rate", sampleRate );
    loaded->synth.reset( new_fluid_synth( loaded->settings.get() ) );
    if ( !loaded->synth || fluid_synth_sfload( loaded->synth.get(), _soundFont.u8string().c_str(), 1 ) == FLUID_FAILED ) {
        throw std::runtime_error( "Cannot load the SoundFont " + _soundFont.u8string() );
    }
    _synth = std::move( loaded );
    setVolume( _volume );
}

void MidiPlayer::open()
{
    if ( _device != 0 ) {
        return;
    }
    SDL_SetMainReady();
    if ( SDL_InitSubSystem( SDL_INIT_AUDIO ) != 0 ) {
        throw std::runtime_error( std::string( "Cannot play music: " ) + SDL_GetError() );
    }
    SDL_AudioSpec format{};
    format.freq = sampleRate;
    format.format = AUDIO_F32SYS;
    format.channels = 2;
    format.samples = 2048;
    format.callback = fill;
    format.userdata = this;
    // SDL converts to whatever the device needs, because no format changes are allowed here.
    _device = SDL_OpenAudioDevice( nullptr, 0, &format, nullptr, 0 );
    if ( _device == 0 ) {
        const std::string error = SDL_GetError();
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
        throw std::runtime_error( "Cannot play music: " + error );
    }
}

void MidiPlayer::fill( void * self, uint8_t * buffer, const int size )
{
    Synth & synth = *static_cast<MidiPlayer *>( self )->_synth;
    const int frames = size / frameSize;
    fluid_synth_write_float( synth.synth.get(), frames, buffer, 0, 2, buffer, 1, 2 );
    // Newer versions of FluidSynth wait for many seconds until really nothing is left of the last note, older ones do not wait.
    fluid_player_t * player = synth.player.get();
    if ( player != nullptr
         && ( fluid_player_get_status( player ) == FLUID_PLAYER_DONE || fluid_player_get_current_tick( player ) >= fluid_player_get_total_ticks( player ) ) ) {
        synth.framesAfterEnd += frames;
    }
}

void MidiPlayer::play( const std::vector<uint8_t> & midi, const double startSeconds )
{
    load();
    open();

    // A new player also works while the previous one still waits to seek. It is cheap, unlike the instruments.
    SDL_LockAudioDevice( _device );
    auto & player = _synth->player;
    player.reset();
    fluid_synth_system_reset( _synth->synth.get() );
    player.reset( new_fluid_player( _synth->synth.get() ) );
    const bool isPlayable = player && fluid_player_add_mem( player.get(), midi.data(), midi.size() ) == FLUID_OK
                            && fluid_player_seek( player.get(), h2::midiTicks( midi, startSeconds ) ) == FLUID_OK && fluid_player_play( player.get() ) == FLUID_OK;
    _synth->framesAfterEnd = 0;
    SDL_UnlockAudioDevice( _device );
    if ( !isPlayable ) {
        throw std::runtime_error( "Cannot play this music" );
    }
    SDL_PauseAudioDevice( _device, 0 );
}

void MidiPlayer::pause()
{
    if ( _device != 0 ) {
        SDL_PauseAudioDevice( _device, 1 );
    }
}

void MidiPlayer::resume()
{
    if ( _device != 0 ) {
        SDL_PauseAudioDevice( _device, 0 );
    }
}

bool MidiPlayer::isPlaying() const
{
    return _synth && _synth->player && _synth->framesAfterEnd < fadingFrames;
}

void MidiPlayer::close()
{
    if ( _device != 0 ) {
        SDL_CloseAudioDevice( _device );
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
        _device = 0;
    }
    if ( _synth ) {
        _synth->player.reset();
    }
}
