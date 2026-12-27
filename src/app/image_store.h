#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <QCache>
#include <QImage>
#include <QPoint>
#include <QString>

#include "h2core/asset.h"
#include "h2core/game_data.h"
#include "h2core/image.h"
#include "h2core/sprite_cache.h"

struct Frame
{
    QImage image; // null if the game stores an empty image
    QPoint offset;
};

using Frames = std::vector<Frame>;

// Loads image files on demand and keeps the recently used ones.
class ImageStore
{
public:
    // Throws std::runtime_error if the folder has no usable game data.
    explicit ImageStore( const QString & gameDir );

    const h2::GameData & data() const
    {
        return _data;
    }

    const h2::Palette & palette() const
    {
        return _palette;
    }

    // For what is drawn piece by piece. The references that it gives out stay valid as long as the store.
    h2::SpriteCache & sprites()
    {
        return _sprites;
    }

    Frames convert( const std::vector<h2::Image> & images ) const;

    // Never null. A file that cannot be loaded gives no frames, see error().
    std::shared_ptr<const Frames> load( const QString & file );

    // Why the given file could not be loaded. Empty if it could.
    QString error( const QString & file );

    // For galleries: loads one frame of a file, or without a number the most representative one.
    // The result is null if there is no such image. The function must not outlive the store.
    std::function<QImage()> imageLoader( const QString & file, int frame = -1 );

    // Draws a picture at an animation step. Throws std::runtime_error if one of its files cannot be used.
    QImage draw( const h2::Picture & picture, int step = 0 );

    // For galleries: draws a picture when it is first needed. The result is null if that fails. The name is for the log.
    std::function<QImage()> imageLoader( const h2::Picture & picture, const QString & name );

private:
    struct Entry
    {
        std::shared_ptr<const Frames> frames;
        QString error;
    };

    const Entry & entry( const QString & file );

    h2::GameData _data;
    h2::Palette _palette;
    QCache<QString, Entry> _cache;
    h2::SpriteCache _sprites;
};

// Converts an image without transparency. Much faster than the way by RGBA pixels.
QImage opaqueImage( const h2::Image & image, const h2::Palette & palette );

// The frame that best represents a file: many start with a tiny placeholder. Returns -1 if there is none.
int representativeFrame( const Frames & frames );
