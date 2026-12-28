#pragma once

#include <functional>

#include <QImage>

#include "h2core/media.h"

class FileCache;

// Draws the volume over time.
QImage drawWaveform( const h2::Sound & sound, const QSize & size );

// Stands for a piece of music, which has no picture of its own.
QImage drawNote( int size );

// For galleries: gets a small picture of a file when it is first needed. The result is null if the file is damaged.
// The function must not outlive the cache.
std::function<QImage()> mediaPictureLoader( const h2::MediaFile & file, FileCache * cache );
