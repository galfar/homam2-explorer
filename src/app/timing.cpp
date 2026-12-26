#include "timing.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QMessageLogger>
#include <QObject>
#include <QWidget>

// Release builds leave out the place in the code, as for all other messages.
#ifdef QT_NO_DEBUG
#define H2_LOGGER( file, line, category ) QMessageLogger( nullptr, 0, nullptr, category )
#else
#define H2_LOGGER( file, line, category ) QMessageLogger( file, line, nullptr, category )
#endif

#ifdef QT_NO_DEBUG
Q_LOGGING_CATEGORY( timingLog, "timing", QtInfoMsg )
#else
Q_LOGGING_CATEGORY( timingLog, "timing" )
#endif

namespace
{
    double milliseconds( const QElapsedTimer & timer )
    {
        return static_cast<double>( timer.nsecsElapsed() ) / 1e6;
    }

    // Waits for the next time that a window paints what has changed, then logs the time and deletes itself.
    class PaintWaiter : public QObject
    {
    public:
        PaintWaiter( QWidget * window, const QString & action, const QElapsedTimer & timer, const char * file, const int line )
            : QObject( window )
            , _action( action )
            , _timer( timer )
            , _file( file )
            , _line( line )
        {
            window->installEventFilter( this );
        }

        bool eventFilter( QObject * window, QEvent * event ) override
        {
            if ( event->type() != QEvent::UpdateRequest ) {
                return false;
            }
            window->removeEventFilter( this );
            // The window paints during this call.
            QCoreApplication::sendEvent( window, event );
            H2_LOGGER( _file, _line, "default" ).info().noquote() << _action + ":" << elapsedText( _timer );
            deleteLater();
            return true;
        }

    private:
        const QString _action;
        const QElapsedTimer _timer;
        const char * const _file;
        const int _line;
    };
}

QString elapsedText( const QElapsedTimer & timer )
{
    return QString::number( milliseconds( timer ), 'f', 1 ) + " ms";
}

StepTiming::StepTiming( const QString & step, const int minimumMs, const char * file, const int line )
    : _step( timingLog().isDebugEnabled() ? step : QString{} )
    , _minimumMs( minimumMs )
    , _file( file )
    , _line( line )
{
    _timer.start();
}

StepTiming::~StepTiming()
{
    if ( _step.isEmpty() || milliseconds( _timer ) < _minimumMs ) {
        return;
    }
    H2_LOGGER( _file, _line, timingLog().categoryName() ).debug().noquote() << "  " + _step + ":" << elapsedText( _timer );
}

void logWhenPainted( QWidget * widget, const QString & action, const QElapsedTimer & timer, const char * file, const int line )
{
    new PaintWaiter( widget->window(), action, timer, file, line );
}
