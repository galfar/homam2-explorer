#pragma once

#include <vector>

#include <QPoint>
#include <QTimer>
#include <QWidget>

#include "h2core/game_data.h"
#include "h2core/sequence.h"
#include "h2core/unit.h"
#include "image_store.h"
#include "sound_player.h"

class ImageView;
class QGridLayout;
class QLabel;
class QListWidget;
class QSlider;
class QToolButton;

// Shows one unit: its animations, stats and sounds.
class UnitView : public QWidget
{
    Q_OBJECT

public:
    explicit UnitView( QWidget * parent = nullptr );

    // The store must outlive the view or the next call. No unit is shown until the next setUnit().
    void setStore( ImageStore * store );

    // Units come from h2::units() and live forever.
    void setUnit( const h2::Unit & unit );

    // Which version of the sprites and animations to show. If the corrected ones are not available, the original ones are used.
    void setVariant( h2::Variant variant );

    // The version that is really shown.
    h2::Variant variant() const;

    // The speed is in percent. Animations that do not end as they begin, such as attacks, can stay at their last frame, or start
    // again after a pause.
    void setAnimation( int speed, bool repeats, int pauseMs );

    // Of the unit's sounds, in percent.
    void setVolume( int percent )
    {
        _player.setVolume( percent );
    }

    ImageView * imageView() const
    {
        return _image;
    }

protected:
    void showEvent( QShowEvent * event ) override;
    void hideEvent( QHideEvent * event ) override;

private:
    void load();
    void loadVariant( h2::Variant variant );
    void fillStats();
    void fillSounds();
    void showSequence( int row );
    void showFrame( int number );
    void step();
    void setPlaying( bool playing );
    void updateTimer();
    bool isAtEnd() const; // of an animation that does not loop
    void playSound( const std::string & file );
    QPoint framePosition( const h2::Sequence & sequence, size_t number ) const;
    const Frame * frame( const h2::Sequence & sequence, size_t number ) const;

    ImageStore * _store = nullptr;
    const h2::Unit * _unit = nullptr;
    Frames _frames;
    std::vector<h2::Sequence> _sequences; // match the rows of the list, headings have no frames
    const h2::Sequence * _current = nullptr;
    QString _chosen; // list entry the user picked last, units without it show the first animation instead
    QTimer _timer;
    bool _playing = true;
    bool _hasEnded = false; // stopped by itself, so the next animation plays again
    int _speed = 100;
    bool _repeats = true;
    int _pauseMs = 700;
    h2::Variant _variant = h2::Variant::Original;
    QString _variantProblem; // why the corrected version is not available, otherwise empty
    SoundPlayer _player;

    QLabel * _title;
    QLabel * _changes;
    ImageView * _image;
    QToolButton * _playButton;
    QSlider * _position;
    QLabel * _frameInfo;
    QListWidget * _list;
    QLabel * _stats;
    QGridLayout * _sounds;
};
