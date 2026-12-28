#include "file_cache.h"

#include <optional>
#include <system_error>

#include <QBuffer>
#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QUuid>
#include <QVariant>

#include "h2core/engine.h"

namespace fs = std::filesystem;

namespace
{
    // Increase it when the tables change, or when the same file gives other names or pictures than before.
    constexpr int contentsVersion = 1;

    // SQLite's codes for a file that is damaged or something else.
    bool isDamaged( const QSqlError & error )
    {
        return error.nativeErrorCode() == "11" || error.nativeErrorCode() == "26";
    }

    // Returns an invalid error if everything went well.
    QSqlError run( const QSqlDatabase & database, const QStringList & statements )
    {
        QSqlQuery query( database );
        for ( const QString & statement : statements ) {
            if ( !query.exec( statement ) ) {
                return query.lastError();
            }
        }
        return {};
    }

    QSqlError prepareTables( QSqlDatabase & database )
    {
        // This way changes do not wait for the disk. After a power failure the last ones may be gone, which does not matter.
        if ( const QSqlError error = run( database, { "PRAGMA journal_mode = WAL", "PRAGMA synchronous = NORMAL" } ); error.isValid() ) {
            return error;
        }

        // Another instance of the program may be doing the same.
        if ( const QSqlError error = run( database, { "BEGIN IMMEDIATE", "CREATE TABLE IF NOT EXISTS contents( version TEXT NOT NULL )" } ); error.isValid() ) {
            return error;
        }
        const QString version = QString( "%1, fheroes2 %2" ).arg( contentsVersion ).arg( QString::fromStdString( h2::engineVersion() ) );
        QString found;
        {
            QSqlQuery query( "SELECT version FROM contents", database );
            if ( query.next() ) {
                found = query.value( 0 ).toString();
            }
        }
        if ( found != version ) {
            const QSqlError error = run( database, { "DROP TABLE IF EXISTS maps", "DROP TABLE IF EXISTS pictures", "DELETE FROM contents",
                                                     "CREATE TABLE maps( path TEXT PRIMARY KEY, file_size INTEGER NOT NULL, file_time INTEGER NOT NULL, "
                                                     "name TEXT NOT NULL, size INTEGER NOT NULL )",
                                                     "CREATE TABLE pictures( path TEXT, part INTEGER, file_size INTEGER NOT NULL, file_time INTEGER NOT NULL, "
                                                     "png BLOB NOT NULL, PRIMARY KEY( path, part ) )",
                                                     "INSERT INTO contents VALUES( '" + version + "' )" } );
            if ( error.isValid() ) {
                return error;
            }
        }
        return run( database, { "COMMIT" } );
    }

    QSqlError open( QSqlDatabase & database )
    {
        return database.open() ? prepareTables( database ) : database.lastError();
    }

    // How a file is recognized.
    struct FileState
    {
        QString path;
        qint64 size = 0;
        qint64 time = 0; // in units that depend on the platform
    };

    // Returns nothing if the file cannot be accessed.
    std::optional<FileState> stateOf( const fs::directory_entry & file )
    {
        std::error_code pathError;
        std::error_code sizeError;
        std::error_code timeError;
        FileState state;
        state.path = QString::fromStdString( fs::absolute( file.path(), pathError ).u8string() );
        state.size = static_cast<qint64>( file.file_size( sizeError ) );
        state.time = static_cast<qint64>( file.last_write_time( timeError ).time_since_epoch().count() );
        return pathError || sizeError || timeError ? std::nullopt : std::make_optional( state );
    }

    // Returns false and logs the reason if it fails.
    bool execute( QSqlQuery & query, const QString & statement, const QVariantList & values )
    {
        bool isDone = query.prepare( statement );
        for ( const QVariant & value : values ) {
            query.addBindValue( value );
        }
        isDone = isDone && query.exec();
        if ( !isDone ) {
            qWarning().noquote() << "Problem with the cache:" << query.lastError().text();
        }
        return isDone;
    }
}

FileCache::FileCache( const QString & path )
    : _path( path )
{
    if ( path.isEmpty() ) {
        return;
    }
    QDir().mkpath( QFileInfo( path ).path() );

    const QString connection = QUuid::createUuid().toString();
    QSqlError error;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase( "QSQLITE", connection );
        database.setDatabaseName( path );
        error = open( database );
        if ( isDamaged( error ) ) {
            qWarning().noquote() << "The cache is damaged and starts anew:" << error.text();
            database.close();
            for ( const char * suffix : { "", "-wal", "-shm" } ) {
                QFile::remove( path + suffix );
            }
            error = open( database );
        }
    }
    if ( error.isValid() ) {
        qWarning().noquote() << "Cannot use the cache" << QDir::toNativeSeparators( path ) + ":" << error.text();
        QSqlDatabase::removeDatabase( connection );
        return;
    }
    _connection = connection;
}

FileCache::~FileCache()
{
    if ( !_connection.isEmpty() ) {
        QSqlDatabase::removeDatabase( _connection );
    }
}

QString FileCache::defaultPath()
{
    return QStandardPaths::writableLocation( QStandardPaths::AppLocalDataLocation ) + "/cache.sqlite";
}

h2::MapHeader FileCache::mapHeader( const fs::directory_entry & file, const std::function<h2::MapHeader()> & read )
{
    const std::optional<FileState> state = _connection.isEmpty() ? std::nullopt : stateOf( file );
    if ( !state ) {
        return read();
    }

    QSqlQuery query( QSqlDatabase::database( _connection ) );
    if ( execute( query, "SELECT name, size FROM maps WHERE path = ? AND file_size = ? AND file_time = ?", { state->path, state->size, state->time } )
         && query.next() ) {
        return { query.value( 0 ).toString().toStdString(), query.value( 1 ).toInt() };
    }
    const h2::MapHeader header = read();
    execute( query, "INSERT OR REPLACE INTO maps( path, file_size, file_time, name, size ) VALUES( ?, ?, ?, ?, ? )",
             { state->path, state->size, state->time, QString::fromStdString( header.name ), header.size } );
    return header;
}

QImage FileCache::picture( const fs::path & file, const qint64 part, const std::function<QImage()> & make )
{
    std::error_code ec;
    const std::optional<FileState> state = _connection.isEmpty() ? std::nullopt : stateOf( fs::directory_entry( file, ec ) );
    if ( !state ) {
        return make();
    }

    QSqlQuery query( QSqlDatabase::database( _connection ) );
    if ( execute( query, "SELECT png FROM pictures WHERE path = ? AND part = ? AND file_size = ? AND file_time = ?",
                  { state->path, part, state->size, state->time } )
         && query.next() ) {
        if ( const QImage image = QImage::fromData( query.value( 0 ).toByteArray(), "PNG" ); !image.isNull() ) {
            return image;
        }
    }
    const QImage image = make();
    QByteArray png;
    QBuffer buffer( &png );
    if ( !image.isNull() && buffer.open( QIODevice::WriteOnly ) && image.save( &buffer, "PNG" ) ) {
        execute( query, "INSERT OR REPLACE INTO pictures( path, part, file_size, file_time, png ) VALUES( ?, ?, ?, ?, ? )",
                 { state->path, part, state->size, state->time, png } );
    }
    return image;
}
