#pragma once

#include <QStringList>

class QTreeWidgetItem;

enum class ExportNaming
{
    Source, // after the game files or the IDs
    TreePath, // the tab and the path in the tree in one name, for example "Units - Knight - Archer"
    TreeFolders // a folder for the tab and each group
};

// The data of a tree item that replaces its text in names of exported files.
constexpr int exportNameRole = Qt::UserRole + 100;

// Changes a text so that all systems accept it as the name of a file or folder.
QString toFileName( const QString & text );

// The names of the groups that an item is in, and of the item itself. If items next to each other have the same name, all
// but the first one get a number.
QStringList exportPath( const QTreeWidgetItem * item );
