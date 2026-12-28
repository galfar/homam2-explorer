#pragma once

#include <filesystem>
#include <functional>

#include <QImage>
#include <QString>

#include "h2core/map.h"

// Remembers what takes long to read from game files, in an SQLite database that stays between the starts of the program.
// An entry is only used as long as the size and the date of its file are the same. All entries are thrown away when the
// version of fheroes2 or of the contents changes.
//
// Nothing depends on the database: if it cannot be used, everything is read from the files again and the log has the reason.
// It can be deleted while the program is not running. Several objects can use the same file at the same time, but each
// object only in the thread that has created it.
class FileCache
{
public:
    // Creates the database if needed. With an empty path nothing is remembered.
    explicit FileCache( const QString & path );
    ~FileCache();

    FileCache( const FileCache & ) = delete;
    FileCache & operator=( const FileCache & ) = delete;

    // Where the program keeps it, next to the log. The names of the organization and the application must be set.
    static QString defaultPath();

    const QString & path() const
    {
        return _path;
    }

    // Both return what is remembered. If there is nothing they call the function and remember its result, but not a null
    // image. Exceptions from the function pass through.
    h2::MapHeader mapHeader( const std::filesystem::directory_entry & file, const std::function<h2::MapHeader()> & read );

    // 'part' tells the pictures of one file apart, for example of the sounds in an archive.
    QImage picture( const std::filesystem::path & file, qint64 part, const std::function<QImage()> & make );

private:
    QString _path;
    QString _connection; // empty if the database cannot be used
};
