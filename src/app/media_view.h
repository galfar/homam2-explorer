#pragma once

// Not <filesystem> first: moc of Qt 6.2 fails if a header starts with it.
#include <memory>
#include <optional>

#include <filesystem>

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include "h2core/media.h"
#include "music_player.h"
#include "sound_player.h"

class ImageView;
class QCheckBox;
class QFormLayout;
class QLabel;
class QSlider;
class QToolButton;

// Plays a sound, a piece of music or a video.
class MediaView : public QWidget
{
    Q_OBJECT

public:
    explicit MediaView( QWidget * parent = nullptr );
    ~MediaView() override;

    // Whether to play what is opened.
    void setAutoPlay( bool autoPlay )
    {
        _autoPlay = autoPlay;
    }

    // The instruments for MIDI. MIDI that is playing goes on with it.
    void setSoundFont( const std::filesystem::path & file );

    // In percent, also for what plays now. The sound of a video counts as sound.
    void setVolume( int sound, int music );

    // Starts to play if the user wants that. Shows errors instead of throwing them.
    void open( const h2::MediaFile & file );

    // Of the open file. Does not disturb it.
    void setTitle( const QString & title );

    void clear();

    ImageView * imageView() const
    {
        return _image;
    }

    bool isPlaying() const
    {
        return _playing;
    }

    // In seconds.
    double position() const;
    double length() const
    {
        return _length;
    }

    void setPlaying( bool playing );
    void seek( double seconds );

signals:
    // Played to the end, and does not repeat.
    void finished();

protected:
    void hideEvent( QHideEvent * event ) override;

private:
    void load( const h2::MediaFile & file );
    void startAt( double seconds );
    void stop();
    void step();
    void showPosition();
    void showError( const QString & text );

    std::optional<h2::Sound> _sound; // of a sound file
    std::unique_ptr<h2::Video> _video;
    bool _isMusic = false;
    std::filesystem::path _soundFont;
    int _soundVolume = 100;
    bool _canSeek = false;
    int _shownFrame = -1;

    double _length = 0; // 0 if unknown
    double _start = 0; // the position when the clock was started
    bool _playing = false;
    bool _autoPlay = true;
    QElapsedTimer _clock;
    QTimer _timer;
    SoundPlayer _soundPlayer;
    MusicPlayer _musicPlayer;

    QLabel * _title;
    ImageView * _image;
    QLabel * _error;
    QToolButton * _playButton;
    QSlider * _slider;
    QLabel * _time;
    QCheckBox * _repeat;
    QFormLayout * _details;
};
