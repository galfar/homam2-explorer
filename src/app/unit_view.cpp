#include "unit_view.h"

#include <algorithm>
#include <exception>
#include <utility>

#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRect>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "image_view.h"
#include "problem_log.h"
#include "timing.h"

namespace
{
    QString costText( const h2::Cost & cost )
    {
        QStringList parts = { UnitView::tr( "%1 gold" ).arg( cost.gold ) };
        const auto add = [&parts]( const uint32_t amount, const QString & resource ) {
            if ( amount > 0 ) {
                parts << QString( "%1 %2" ).arg( amount ).arg( resource );
            }
        };
        add( cost.wood, UnitView::tr( "wood" ) );
        add( cost.mercury, UnitView::tr( "mercury" ) );
        add( cost.ore, UnitView::tr( "ore" ) );
        add( cost.sulfur, UnitView::tr( "sulfur" ) );
        add( cost.crystal, UnitView::tr( "crystal" ) );
        add( cost.gems, UnitView::tr( "gems" ) );
        return parts.join( ", " );
    }
}

UnitView::UnitView( QWidget * parent )
    : QWidget( parent )
    , _title( new QLabel )
    , _changes( new QLabel )
    , _image( new ImageView )
    , _playButton( new QToolButton )
    , _position( new QSlider( Qt::Horizontal ) )
    , _frameInfo( new QLabel )
    , _list( new QListWidget )
    , _stats( new QLabel )
    , _sounds( new QGridLayout )
{
    QFont titleFont = _title->font();
    titleFont.setPointSizeF( titleFont.pointSizeF() * 1.5 );
    titleFont.setBold( true );
    _title->setFont( titleFont );

    _image->setZoom( 3 );
    // There is often room for a long attack around the unit, but no need to scroll there. Dragging still works.
    _image->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    _image->setVerticalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    _position->setPageStep( 1 );
    _playButton->setToolTip( tr( "Play or pause" ) );
    _stats->setWordWrap( true );
    _stats->setTextInteractionFlags( Qt::TextSelectableByMouse );
    _timer.setSingleShot( true );
    _timer.setTimerType( Qt::PreciseTimer );

    auto * top = new QHBoxLayout;
    top->addWidget( _title );
    top->addSpacing( 12 );
    top->addWidget( _changes );
    top->addStretch();

    auto * controls = new QHBoxLayout;
    controls->addWidget( _playButton );
    controls->addWidget( _position, 1 );
    controls->addWidget( _frameInfo );

    auto * left = new QVBoxLayout;
    left->addWidget( _image, 1 );
    left->addLayout( controls );

    auto * soundBox = new QGroupBox( tr( "Sounds" ) );
    soundBox->setLayout( _sounds );

    auto * side = new QWidget;
    side->setFixedWidth( 280 );
    auto * right = new QVBoxLayout( side );
    right->setContentsMargins( 0, 0, 0, 0 );
    right->addWidget( _list, 1 );
    right->addWidget( _stats );
    right->addWidget( soundBox );

    auto * middle = new QHBoxLayout;
    middle->addLayout( left, 1 );
    middle->addWidget( side );

    auto * layout = new QVBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addLayout( top );
    layout->addLayout( middle, 1 );

    // Only what the user selects gets here, loading a unit blocks the signal.
    connect( _list, &QListWidget::currentRowChanged, this, [this]( const int row ) {
        if ( const QListWidgetItem * item = _list->item( row ) ) {
            _chosen = item->text();
        }
        showSequence( row );
    } );
    connect( _playButton, &QToolButton::clicked, this, [this]() { setPlaying( !_playing ); } );
    connect( _position, &QSlider::valueChanged, this, [this]( const int number ) {
        setPlaying( false );
        showFrame( number );
    } );
    connect( &_timer, &QTimer::timeout, this, &UnitView::step );

    setPlaying( true );
}

h2::Variant UnitView::variant() const
{
    return _variantProblem.isEmpty() ? _variant : h2::Variant::Original;
}

void UnitView::setVariant( const h2::Variant variant )
{
    if ( variant != _variant ) {
        _variant = variant;
        _variantProblem.clear();
        load();
    }
}

void UnitView::setAnimation( const int speed, const bool repeats, const int pauseMs )
{
    _speed = speed;
    _repeats = repeats;
    _pauseMs = pauseMs;
    if ( _hasEnded && _repeats ) {
        setPlaying( true );
    }
    else {
        updateTimer();
    }
}

void UnitView::setStore( ImageStore * store )
{
    _timer.stop();
    _store = store;
    _unit = nullptr;
    _variantProblem.clear();
}

void UnitView::setUnit( const h2::Unit & unit )
{
    _unit = &unit;
    fillStats();
    fillSounds();
    load();
}

void UnitView::load()
{
    if ( _store == nullptr || _unit == nullptr ) {
        return;
    }

    _timer.stop();
    _current = nullptr;
    _changes->setText( _variantProblem.isEmpty() ? tr( "Original sprites" ) : tr( "Original sprites, the corrected ones are not available" ) );
    _changes->setToolTip( _variantProblem );
    try {
        loadVariant( variant() );
    }
    catch ( const std::exception & error ) {
        logProblem( QString::fromStdString( _unit->name ), error );
        _frames.clear();
        _sequences.clear();
        const QSignalBlocker blocker( _list );
        _list->clear();
        _image->setImage( {} );
        _frameInfo->clear();
        const QString reason = QString::fromStdString( error.what() );
        if ( variant() == h2::Variant::Original ) {
            _changes->setText( reason );
            return;
        }
        // Go back to what works, also for the next units.
        _variantProblem = reason;
        load();
    }
}

void UnitView::loadVariant( const h2::Variant variant )
{
    const StepTiming timing( "Load " + QString::fromStdString( _unit->name ) );
    const std::vector<h2::Image> images = _store->data().unitSprites( *_unit, variant );
    const h2::UnitAnimations animations = _store->data().unitAnimations( *_unit, variant );

    if ( variant == h2::Variant::Fheroes2 ) {
        const bool sameImages = images == _store->data().unitSprites( *_unit );
        const bool sameAnimations = animations.animations == _store->data().unitAnimations( *_unit ).animations;
        _changes->setText( sameImages && sameAnimations ? tr( "No corrections" )
                           : sameImages                 ? tr( "Corrected animations" )
                           : sameAnimations             ? tr( "Corrected sprites" )
                                                        : tr( "Corrected sprites and animations" ) );
    }

    _frames = _store->convert( images );

    h2::UnitSequences sequences = h2::unitSequences( animations );
    const QSignalBlocker blocker( _list );
    _list->clear();
    _sequences.clear();
    const auto addHeading = [this]( const QString & text ) {
        auto * item = new QListWidgetItem( text, _list );
        item->setFlags( Qt::NoItemFlags );
        _sequences.emplace_back();
    };
    const auto addAll = [this]( std::vector<h2::Sequence> & added ) {
        for ( h2::Sequence & sequence : added ) {
            new QListWidgetItem( "  " + QString::fromStdString( sequence.title ), _list );
            _sequences.push_back( std::move( sequence ) );
        }
    };
    addHeading( tr( "Actions" ) );
    addAll( sequences.actions );
    addHeading( tr( "Stored animations" ) );
    addAll( sequences.parts );

    // Center on the standing unit, and make room for everything it does. This way it does not jump when another animation is selected.
    QRect standing;
    QRect all;
    for ( const h2::Sequence & sequence : _sequences ) {
        for ( size_t i = 0; i < sequence.frames.size(); ++i ) {
            if ( const Frame * shown = frame( sequence, i ) ) {
                const QRect rect( framePosition( sequence, i ), shown->image.size() );
                all |= rect;
                if ( standing.isEmpty() ) {
                    standing = rect;
                }
            }
        }
    }
    const QPoint center = standing.center();
    const int halfWidth = std::max( center.x() - all.left(), all.right() + 1 - center.x() );
    const int halfHeight = std::max( center.y() - all.top(), all.bottom() + 1 - center.y() );
    _image->setArea( QRectF( center.x() - halfWidth, center.y() - halfHeight, 2 * halfWidth, 2 * halfHeight ) );
    _image->centerOn( center );

    // Keep the chosen animation when switching to another unit or variant, also after units that do not have it.
    const QList<QListWidgetItem *> same = _chosen.isEmpty() ? QList<QListWidgetItem *>{} : _list->findItems( _chosen, Qt::MatchExactly );
    _list->setCurrentRow( same.isEmpty() ? 1 : _list->row( same.front() ) );
    showSequence( _list->currentRow() );
}

const Frame * UnitView::frame( const h2::Sequence & sequence, const size_t number ) const
{
    const auto index = static_cast<size_t>( sequence.frames[number] );
    return index < _frames.size() && !_frames[index].image.isNull() ? &_frames[index] : nullptr;
}

QPoint UnitView::framePosition( const h2::Sequence & sequence, const size_t number ) const
{
    return _frames[static_cast<size_t>( sequence.frames[number] )].offset - QPoint( sequence.shiftX[number], 0 );
}

void UnitView::showSequence( const int row )
{
    if ( row < 0 || row >= static_cast<int>( _sequences.size() ) || _sequences[static_cast<size_t>( row )].frames.empty() ) {
        return;
    }
    _current = &_sequences[static_cast<size_t>( row )];
    {
        const QSignalBlocker blocker( _position );
        _position->setRange( 0, static_cast<int>( _current->frames.size() ) - 1 );
    }
    if ( _hasEnded ) {
        setPlaying( true );
    }
    showFrame( 0 );
}

void UnitView::showFrame( const int number )
{
    if ( _current == nullptr || number < 0 || number >= static_cast<int>( _current->frames.size() ) ) {
        return;
    }
    const auto index = static_cast<size_t>( number );
    if ( const Frame * shown = frame( *_current, index ) ) {
        _image->showImageAt( shown->image, framePosition( *_current, index ) );
    }
    else {
        _image->showImageAt( {}, {} );
    }
    {
        const QSignalBlocker blocker( _position );
        _position->setValue( number );
    }
    _frameInfo->setText( tr( "%1 of %2, sprite %3" ).arg( number + 1 ).arg( _current->frames.size() ).arg( _current->frames[index] ) );
    updateTimer();
}

void UnitView::step()
{
    if ( _current != nullptr ) {
        showFrame( ( _position->value() + 1 ) % static_cast<int>( _current->frames.size() ) );
    }
}

void UnitView::setPlaying( const bool playing )
{
    _playing = playing;
    _hasEnded = false;
    _playButton->setIcon( style()->standardIcon( playing ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay ) );
    if ( playing && !_repeats && isAtEnd() ) {
        showFrame( 0 );
    }
    else {
        updateTimer();
    }
}

bool UnitView::isAtEnd() const
{
    return _current != nullptr && !_current->loops && _position->value() == _position->maximum();
}

void UnitView::updateTimer()
{
    if ( !_playing || _current == nullptr || !isVisible() ) {
        _timer.stop();
        return;
    }
    if ( isAtEnd() && !_repeats ) {
        setPlaying( false );
        _hasEnded = true;
        return;
    }
    _timer.start( isAtEnd() ? _pauseMs : std::max( 1, _current->frameMs * 100 / _speed ) );
}

void UnitView::showEvent( QShowEvent * event )
{
    QWidget::showEvent( event );
    updateTimer();
}

void UnitView::hideEvent( QHideEvent * event )
{
    QWidget::hideEvent( event );
    _timer.stop();
    _player.close();
}

void UnitView::fillStats()
{
    _title->setText( QString::fromStdString( _unit->name ) );

    QString html = "<table cellspacing=\"0\">";
    const auto add = [&html]( const QString & label, const QString & value ) {
        html += QString( "<tr><td style=\"padding-right: 12px\">%1</td><td>%2</td></tr>" ).arg( label.toHtmlEscaped(), value.toHtmlEscaped() );
    };
    QString race = QString::fromUtf8( h2::raceName( _unit->race ).data() );
    race[0] = race[0].toUpper();
    add( tr( "Race" ), tr( "%1, level %2" ).arg( race ).arg( _unit->level ) );
    add( tr( "Attack" ), QString::number( _unit->attack ) );
    add( tr( "Defense" ), QString::number( _unit->defense ) );
    add( tr( "Damage" ), QString( "%1–%2" ).arg( _unit->damageMin ).arg( _unit->damageMax ) );
    add( tr( "Hit points" ), QString::number( _unit->hp ) );
    add( tr( "Speed" ), QString::number( _unit->speed ) );
    if ( _unit->shots > 0 ) {
        add( tr( "Shots" ), QString::number( _unit->shots ) );
    }
    add( tr( "Growth" ), tr( "%1 per week" ).arg( _unit->growth ) );
    add( tr( "Cost" ), costText( _unit->cost ) );
    QStringList abilities;
    for ( const std::string & ability : _unit->abilities ) {
        abilities << QString::fromStdString( ability );
    }
    if ( !abilities.isEmpty() ) {
        add( tr( "Abilities" ), abilities.join( ' ' ) );
    }
    add( tr( "Files" ), QString::fromStdString( _unit->spriteFile + ", " + _unit->animationFile ) );
    _stats->setText( html + "</table>" );
}

void UnitView::fillSounds()
{
    while ( QLayoutItem * item = _sounds->takeAt( 0 ) ) {
        delete item->widget();
        delete item;
    }

    const h2::UnitSounds & s = _unit->sounds;
    int count = 0;
    const auto add = [this, &count]( const QString & title, const std::string & file ) {
        if ( file.empty() ) {
            return;
        }
        auto * button = new QPushButton( title );
        button->setToolTip( QString::fromStdString( file ) );
        connect( button, &QPushButton::clicked, this, [this, file]() { playSound( file ); } );
        _sounds->addWidget( button, count / 3, count % 3 );
        ++count;
    };
    add( tr( "Attack" ), s.attack );
    add( tr( "Shot" ), s.shot );
    add( tr( "Explosion" ), s.explosion );
    add( tr( "Move" ), s.movement );
    add( tr( "Take off" ), s.takeoff );
    add( tr( "Land" ), s.landing );
    add( tr( "Damage" ), s.wince );
    add( tr( "Death" ), s.death );
}

void UnitView::playSound( const std::string & file )
{
    try {
        _player.play( _store->data().loadSound( file ) );
    }
    catch ( const std::exception & error ) {
        logProblem( QString::fromStdString( file ), error );
        QMessageBox::warning( this, tr( "Cannot play the sound" ), QString::fromStdString( error.what() ) );
    }
}
