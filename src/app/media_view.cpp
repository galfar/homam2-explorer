#include "media_view.h"

#include <algorithm>
#include <exception>
#include <string>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QDir>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "image_store.h"
#include "image_view.h"
#include "media_picture.h"
#include "problem_log.h"
#include "property_form.h"
#include "timing.h"

namespace
{
    constexpr int stepsPerSecond = 100; // of the slider
    constexpr int updateMs = 15;
    constexpr QSize waveformSize( 600, 200 );

    QString timeText( const double seconds )
    {
        const int tenths = static_cast<int>( seconds * 10 );
        return QString( "%1:%2.%3" ).arg( tenths / 600 ).arg( tenths / 10 % 60, 2, 10, QChar( '0' ) ).arg( tenths % 10 );
    }

    std::string soundFormat( const h2::Sound & sound )
    {
        return std::to_string( sound.sampleRate ) + " Hz, " + std::to_string( sound.bitsPerSample ) + " bits, " + ( sound.channels == 1 ? "mono" : "stereo" );
    }
}

MediaView::MediaView( QWidget * parent )
    : QWidget( parent )
    , _title( new QLabel )
    , _image( new ImageView )
    , _error( new QLabel )
    , _playButton( new QToolButton )
    , _slider( new QSlider( Qt::Horizontal ) )
    , _time( new QLabel )
    , _repeat( new QCheckBox( tr( "Repeat" ) ) )
    , _details( new QFormLayout )
{
    QFont titleFont = _title->font();
    titleFont.setPointSizeF( titleFont.pointSizeF() * 1.5 );
    titleFont.setBold( true );
    _title->setFont( titleFont );
    _error->setWordWrap( true );
    _error->hide();
    _playButton->setToolTip( tr( "Play or pause" ) );
    _timer.setInterval( updateMs );
    _timer.setTimerType( Qt::PreciseTimer );

    auto * controls = new QHBoxLayout;
    controls->addWidget( _playButton );
    controls->addWidget( _slider, 1 );
    controls->addWidget( _time );
    controls->addWidget( _repeat );

    auto * left = new QVBoxLayout;
    left->addWidget( _image, 1 );
    left->addWidget( _error );
    left->addLayout( controls );

    auto * side = new QWidget;
    side->setFixedWidth( 260 );
    side->setLayout( _details );
    _details->setContentsMargins( 0, 0, 0, 0 );

    auto * middle = new QHBoxLayout;
    middle->addLayout( left, 1 );
    middle->addWidget( side );

    auto * layout = new QVBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addWidget( _title );
    layout->addLayout( middle, 1 );

    connect( _playButton, &QToolButton::clicked, this, [this]() { setPlaying( !_playing ); } );
    connect( _slider, &QSlider::valueChanged, this, [this]( const int value ) { seek( static_cast<double>( value ) / stepsPerSecond ); } );
    connect( &_timer, &QTimer::timeout, this, &MediaView::step );
    clear();
}

MediaView::~MediaView() = default;

void MediaView::clear()
{
    stop();
    _musicPlayer.close();
    _sound.reset();
    _video.reset();
    _isMusic = false;
    _canSeek = false;
    _shownFrame = -1;
    _length = 0;
    _start = 0;
    _title->clear();
    _error->hide();
    _image->setImage( {} );
    fillForm( _details, {}, "\n" );
    _playButton->setEnabled( false );
    showPosition();
}

void MediaView::setTitle( const QString & title )
{
    _title->setText( title );
}

void MediaView::setSoundFont( const std::filesystem::path & file )
{
    if ( file == _soundFont ) {
        return;
    }
    _soundFont = file;
    const bool goesOn = _playing && _isMusic && _musicPlayer.isMidi();
    if ( goesOn ) {
        stop();
    }
    _musicPlayer.setSoundFont( file );
    if ( goesOn ) {
        startAt( _start );
    }
}

void MediaView::setVolume( const int sound, const int music )
{
    _musicPlayer.setVolume( music );
    if ( sound == _soundVolume ) {
        return;
    }
    _soundVolume = sound;
    _soundPlayer.setVolume( sound );
    if ( _playing && !_isMusic ) {
        startAt( position() );
    }
}

void MediaView::open( const h2::MediaFile & file )
{
    clear();
    setTitle( QString::fromStdString( file.title ) );
    try {
        load( file );
    }
    catch ( const std::exception & error ) {
        showError( QString::fromStdString( error.what() ) );
        return;
    }
    _playButton->setEnabled( true );
    showPosition();
    if ( _autoPlay && isVisible() ) {
        setPlaying( true );
    }
}

void MediaView::load( const h2::MediaFile & file )
{
    const StepTiming timing( "Load " + QString::fromStdString( file.file ) );
    std::vector<h2::Property> details = { { "File", file.file }, { "Stored in", QDir::toNativeSeparators( QString::fromStdString( file.path.u8string() ) ).toStdString() } };

    switch ( file.kind ) {
    case h2::MediaKind::Sound:
        _sound = h2::loadSound( file );
        _length = _sound->seconds();
        _canSeek = true;
        _image->setImage( drawWaveform( *_sound, waveformSize ) );
        details.push_back( { "Sound", soundFormat( *_sound ) } );
        break;
    case h2::MediaKind::Music: {
        h2::Music music = h2::loadMusic( file );
        _isMusic = true;
        _length = music.seconds;
        _canSeek = _length > 0;
        _image->setImage( drawNote( 256 ) );
        details.push_back( { "Format", music.extension == ".mid" ? std::string( "XMI, played as MIDI" ) : QString::fromStdString( music.extension ).mid( 1 ).toUpper().toStdString() } );
        _musicPlayer.setMusic( std::move( music ) );
        break;
    }
    case h2::MediaKind::Video: {
        _video = std::make_unique<h2::Video>( h2::readMedia( file ) );
        _length = _video->frameCount() / _video->framesPerSecond();
        _canSeek = true;
        _image->setImage( _video->isSoundOnly() ? drawWaveform( _video->sound(), waveformSize ) : opaqueImage( _video->image(), _video->palette() ) );
        _shownFrame = 0;
        details.push_back( { "Size", std::to_string( _video->width() ) + " x " + std::to_string( _video->height() ) } );
        details.push_back( { "Frames", _video->frameCount() } );
        details.push_back( { "Frames per second", QString::number( _video->framesPerSecond(), 'f', 1 ).toStdString() } );
        details.push_back( { "Sound", _video->sound().samples.empty() ? std::string( "none" ) : soundFormat( _video->sound() ) } );
        break;
    }
    }
    if ( _length > 0 ) {
        details.push_back( { "Length", timeText( _length ).toStdString() } );
    }
    fillForm( _details, details, "\n" );
}

double MediaView::position() const
{
    const double position = _start + ( _playing ? static_cast<double>( _clock.elapsed() ) / 1000 : 0 );
    return _length > 0 ? std::min( position, _length ) : position;
}

void MediaView::setPlaying( const bool playing )
{
    if ( playing == _playing || !_playButton->isEnabled() ) {
        return;
    }
    if ( !playing ) {
        stop();
        showPosition();
        return;
    }
    startAt( _length > 0 && _start >= _length ? 0 : _start );
}

void MediaView::seek( const double seconds )
{
    if ( !_canSeek ) {
        return;
    }
    const double target = std::clamp( seconds, 0.0, _length );
    if ( _playing ) {
        startAt( target );
    }
    else {
        _start = target;
        showPosition();
    }
}

void MediaView::startAt( const double seconds )
{
    const StepTiming timing( "Start to play" );
    try {
        if ( _isMusic ) {
            _musicPlayer.play( seconds );
            if ( _length <= 0 ) {
                // The player knows more formats than we do.
                _length = _musicPlayer.length();
                _canSeek = _length > 0;
            }
        }
        else if ( const h2::Sound * sound = _video ? &_video->sound() : _sound ? &*_sound : nullptr; sound != nullptr && !sound->samples.empty() ) {
            _soundPlayer.play( *sound, seconds );
        }
        _error->hide();
    }
    catch ( const std::exception & error ) {
        showError( QString::fromStdString( error.what() ) );
        // The pictures of a video are worth watching without its sound.
        if ( !_video ) {
            stop();
            return;
        }
    }
    _start = seconds;
    _clock.start();
    _playing = true;
    _playButton->setIcon( style()->standardIcon( QStyle::SP_MediaPause ) );
    _timer.start();
    showPosition();
}

void MediaView::stop()
{
    _start = _playing ? position() : _start;
    _playing = false;
    _timer.stop();
    _soundPlayer.stop();
    _musicPlayer.pause( _start );
    _playButton->setIcon( style()->standardIcon( QStyle::SP_MediaPlay ) );
}

void MediaView::step()
{
    const bool isAtEnd = _isMusic ? !_musicPlayer.isPlaying() : position() >= _length;
    if ( !isAtEnd ) {
        showPosition();
    }
    else if ( _repeat->isChecked() ) {
        startAt( 0 );
    }
    else {
        stop();
        // Ready to start again.
        _start = _video ? _length : 0;
        showPosition();
        emit finished();
    }
}

void MediaView::showPosition()
{
    const double now = position();
    {
        const QSignalBlocker blocker( _slider );
        _slider->setEnabled( _canSeek );
        _slider->setRange( 0, static_cast<int>( _length * stepsPerSecond ) );
        _slider->setPageStep( std::max( 1, _slider->maximum() / 10 ) );
        _slider->setValue( static_cast<int>( now * stepsPerSecond ) );
    }
    _time->setText( _length > 0 ? tr( "%1 of %2" ).arg( timeText( now ), timeText( _length ) ) : timeText( now ) );

    if ( !_video || _video->isSoundOnly() ) {
        return;
    }
    const int frame = std::min( static_cast<int>( now * _video->framesPerSecond() ), _video->frameCount() - 1 );
    if ( frame == _shownFrame ) {
        return;
    }
    _shownFrame = frame;
    try {
        _video->seek( frame );
        _image->showImageAt( opaqueImage( _video->image(), _video->palette() ), {} );
    }
    catch ( const std::exception & error ) {
        stop();
        showError( QString::fromStdString( error.what() ) );
    }
}

void MediaView::showError( const QString & text )
{
    logProblem( _title->text(), text );
    _error->setText( text );
    _error->show();
}

void MediaView::hideEvent( QHideEvent * event )
{
    QWidget::hideEvent( event );
    setPlaying( false );
    _soundPlayer.close();
    _musicPlayer.close();
    if ( _isMusic && !_canSeek ) {
        _start = 0; // it can only go on as long as the player is open
    }
}
