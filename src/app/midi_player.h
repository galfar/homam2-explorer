#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

// Plays one piece of MIDI music at a time with FluidSynth. SDL only takes the finished sound.
class MidiPlayer
{
public:
    MidiPlayer();
    ~MidiPlayer();

    MidiPlayer( const MidiPlayer & ) = delete;
    MidiPlayer & operator=( const MidiPlayer & ) = delete;

    // The instruments that the system has, if there are any: a SoundFont, or the DLS file of Windows.
    static std::filesystem::path systemSoundFont();

    // Stops the music if this changes something.
    void setSoundFont( const std::filesystem::path & file );

    // In percent, also for what plays now.
    void setVolume( int percent );

    // Stops the previous music. Throws std::runtime_error if this one cannot be played.
    void play( const std::vector<uint8_t> & midi, double startSeconds );

    void pause();

    // Goes on where it was paused, with all notes that were heard then.
    void resume();

    // False once the end is reached and the last notes had time to fade.
    bool isPlaying() const;

    // Stops and frees the audio device, but keeps the instruments, which take a while to load.
    void close();

private:
    struct Synth;

    static void fill( void * self, uint8_t * buffer, int size );

    void load();
    void open();

    std::filesystem::path _soundFont;
    int _volume = 100;
    uint32_t _device = 0;
    std::unique_ptr<Synth> _synth; // with the instruments. The device uses it from a thread of its own while it is open.
};
