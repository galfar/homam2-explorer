#pragma once

#include <memory>
#include <vector>

#include <QCache>
#include <QImage>
#include <QPoint>
#include <QString>

#include "h2core/game_data.h"
#include "h2core/image.h"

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

    Frames convert( const std::vector<h2::Image> & images ) const;

    // Never null. A file that cannot be loaded gives no frames, see error().
    std::shared_ptr<const Frames> load( const QString & file );

    // Why the given file could not be loaded. Empty if it could.
    QString error( const QString & file );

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
};

// The frame that best represents a file: many start with a tiny placeholder. Returns -1 if there is none.
int representativeFrame( const Frames & frames );
