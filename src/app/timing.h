#pragma once

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QString>

class QWidget;

// Timings go to the log. Those of whole actions are always there. The steps inside of them are debug messages of this
// category, which are on in debug builds and with the option --timings.
Q_DECLARE_LOGGING_CATEGORY( timingLog )

// "12.3 ms"
QString elapsedText( const QElapsedTimer & timer );

// Logs how long a step takes, from here to the end of the block. Steps faster than 'minimumMs' are left out.
// The message is said to come from where the object was created.
class StepTiming
{
public:
    explicit StepTiming( const QString & step, int minimumMs = 1, const char * file = __builtin_FILE(), int line = __builtin_LINE() );
    ~StepTiming();

    StepTiming( const StepTiming & ) = delete;
    StepTiming & operator=( const StepTiming & ) = delete;

private:
    QString _step; // empty if timings are off
    int _minimumMs;
    const char * _file;
    int _line;
    QElapsedTimer _timer;
};

// Logs how long an action takes that began with 'timer', until its result has been painted in the window of 'widget'.
// Many things are only loaded when they are painted.
void logWhenPainted( QWidget * widget, const QString & action, const QElapsedTimer & timer, const char * file = __builtin_FILE(),
                     int line = __builtin_LINE() );
