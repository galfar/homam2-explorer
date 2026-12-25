#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>

class QString;
class QWidget;

// Asks for a folder, then calls exportItem( index, folder ) for each item while showing the progress.
// Exceptions do not stop the export, their messages are shown at the end.
void exportToFolder( QWidget * parent, const QString & title, size_t itemCount, const std::function<void( size_t, const std::filesystem::path & )> & exportItem );
