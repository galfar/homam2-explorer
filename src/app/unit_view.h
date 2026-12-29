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
class QComboBox;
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

    // Which version of the sprites and animations is shown. Kept when another unit is selected.
    h2::Variant variant() const;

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
    SoundPlayer _player;

    QLabel * _title;
    QComboBox * _variant;
    QLabel * _changes;
    ImageView * _image;
    QToolButton * _playButton;
    QSlider * _position;
    QLabel * _frameInfo;
    QListWidget * _list;
    QLabel * _stats;
    QGridLayout * _sounds;
};
