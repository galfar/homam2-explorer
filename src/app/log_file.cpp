#include "log_file.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QtGlobal>

namespace
{
    constexpr qint64 maximumSize = 1024 * 1024;

    // Messages can come from any thread.
    QMutex mutex;
    QFile * file = nullptr;
    QtMessageHandler previousHandler = nullptr;

    const char * levelName( const QtMsgType type )
    {
        switch ( type ) {
        case QtDebugMsg:
            return "debug  ";
        case QtInfoMsg:
            return "info   ";
        case QtWarningMsg:
            return "warning";
        case QtCriticalMsg:
            return "error  ";
        case QtFatalMsg:
            return "fatal  ";
        }
        return "       ";
    }

    void writeMessage( const QtMsgType type, const QMessageLogContext & context, const QString & message )
    {
        {
            const QMutexLocker lock( &mutex );
            if ( file != nullptr ) {
                const QString time = QDateTime::currentDateTime().toString( "yyyy-MM-dd HH:mm:ss.zzz" );
                // Only debug builds know the place in the code.
                const QString place = context.file == nullptr ? QString{} : QString( " (%1:%2)" ).arg( QFileInfo( context.file ).fileName() ).arg( context.line );
                file->write( QString( time + ' ' + QLatin1String( levelName( type ) ) + ' ' + message + place + '\n' ).toUtf8() );
                // Otherwise the last messages before a crash would be lost.
                file->flush();
            }
        }
        if ( previousHandler != nullptr ) {
            previousHandler( type, context, message );
        }
    }
}

LogFile::LogFile( const QString & path )
{
    QDir().mkpath( QFileInfo( path ).path() );
    if ( QFileInfo( path ).size() > maximumSize ) {
        QFile::remove( path + ".old" );
        QFile::rename( path, path + ".old" );
    }

    auto * opened = new QFile( path );
    if ( !opened->open( QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text ) ) {
        qWarning().noquote() << "Cannot write the log file" << QDir::toNativeSeparators( path ) + ":" << opened->errorString();
        delete opened;
        return;
    }
    file = opened;
    previousHandler = qInstallMessageHandler( writeMessage );
}

LogFile::~LogFile()
{
    if ( file == nullptr ) {
        return;
    }
    qInstallMessageHandler( previousHandler );
    const QMutexLocker lock( &mutex );
    delete file;
    file = nullptr;
}

QString LogFile::defaultPath()
{
    return QStandardPaths::writableLocation( QStandardPaths::AppLocalDataLocation ) + "/h2explorer.log";
}
