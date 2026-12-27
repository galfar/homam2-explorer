#include "problem_log.h"

#include <QDebug>
#include <QSet>

#include "h2core/game_data.h"
#include "logger.h"

namespace
{
    QSet<QString> logged;

    void logOnce( const QString & text, const char * file, const int line )
    {
        if ( !logged.contains( text ) ) {
            logged.insert( text );
            H2_LOGGER( file, line, "default" ).warning().noquote() << text;
        }
    }
}

void logProblem( const QString & subject, const std::exception & error, const char * file, const int line )
{
    if ( const auto * artwork = dynamic_cast<const h2::ArtworkError *>( &error ) ) {
        logOnce( QString::fromStdString( artwork->problem() ), file, line );
        return;
    }
    logProblem( subject, QString::fromStdString( error.what() ), file, line );
}

void logProblem( const QString & subject, const QString & error, const char * file, const int line )
{
    // Many messages begin with the name of the file.
    logOnce( "Problem with " + ( error.startsWith( subject + ": " ) ? error : subject + ": " + error ), file, line );
}

void forgetProblems()
{
    logged.clear();
}
