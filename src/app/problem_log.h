#pragma once

#include <exception>

#include <QString>

// Logs a warning that 'subject', such as a file or an object, cannot be shown completely. The same problem is logged only
// once, because many things are drawn again and again. If fheroes2's own images are missing, that is also logged only once
// for everything that needs them. Only for the main thread.
void logProblem( const QString & subject, const std::exception & error, const char * file = __builtin_FILE(), int line = __builtin_LINE() );
void logProblem( const QString & subject, const QString & error, const char * file = __builtin_FILE(), int line = __builtin_LINE() );

// Logs all problems again, for example with another game folder.
void forgetProblems();
