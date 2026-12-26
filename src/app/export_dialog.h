#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>

class QString;
class QWidget;

// The folder of the last export, also of an earlier start. Empty if there is none or it is gone.
QString lastExportFolder();
void setLastExportFolder( const QString & dir );

// Asks for a folder, then calls exportItem( index, folder ) for each item while showing the progress.
// Exceptions do not stop the export, their messages are shown at the end.
void exportToFolder( QWidget * parent, const QString & title, size_t itemCount, const std::function<void( size_t, const std::filesystem::path & )> & exportItem );
