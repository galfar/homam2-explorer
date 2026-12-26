#pragma once

#include <QString>

// Writes all messages of qInfo(), qWarning() and so on to a file, also those of Qt itself, as long as it exists.
// They still go where they went before too. There can be only one at a time.
class LogFile
{
public:
    // Appends to the file. If it has become too large, it is first renamed to end with ".old", replacing the one before.
    // The program goes on without a log if the file cannot be written.
    explicit LogFile( const QString & path );
    ~LogFile();

    LogFile( const LogFile & ) = delete;
    LogFile & operator=( const LogFile & ) = delete;

    // Where the program keeps its log. The names of the organization and the application must be set.
    static QString defaultPath();
};
