#include "export_names.h"

#include <QTreeWidget>

namespace
{
    // The whole path of a file is limited on Windows. Only few titles are longer.
    constexpr int maximumLength = 60;

    QString nameOf( const QTreeWidgetItem * item )
    {
        const QString name = item->data( 0, exportNameRole ).toString();
        return toFileName( name.isEmpty() ? item->text( 0 ) : name );
    }

    QString uniqueName( const QTreeWidgetItem * item )
    {
        const QString name = nameOf( item );
        const QTreeWidgetItem * parent = item->parent() != nullptr ? item->parent() : item->treeWidget()->invisibleRootItem();
        int number = 1;
        for ( int i = 0; parent->child( i ) != item; ++i ) {
            // Windows and macOS ignore case.
            number += nameOf( parent->child( i ) ).compare( name, Qt::CaseInsensitive ) == 0 ? 1 : 0;
        }
        return number == 1 ? name : QString( "%1 (%2)" ).arg( name ).arg( number );
    }
}

QString toFileName( const QString & text )
{
    QString name;
    for ( const QChar c : text ) {
        if ( c == ':' ) {
            name += " -";
        }
        else if ( c == '"' ) {
            name += '\'';
        }
        else if ( c.unicode() < 0x20 || c == '?' ) {
            name += ' ';
        }
        else if ( QString( "<>/\\|*" ).contains( c ) ) {
            name += '-';
        }
        else {
            name += c;
        }
    }
    name = name.simplified();
    if ( name.size() > maximumLength ) {
        name.truncate( name.at( maximumLength - 1 ).isHighSurrogate() ? maximumLength - 1 : maximumLength );
    }
    // Windows drops these at the end, and files that begin with a dot are hidden elsewhere.
    while ( name.endsWith( '.' ) || name.endsWith( ' ' ) ) {
        name.chop( 1 );
    }
    while ( name.startsWith( '.' ) || name.startsWith( ' ' ) ) {
        name.remove( 0, 1 );
    }
    // Devices of Windows, also with an extension.
    static const QStringList devices = { "CON", "PRN", "AUX", "NUL" };
    const QString stem = name.section( '.', 0, 0 ).toUpper();
    const bool isPort = stem.size() == 4 && ( stem.startsWith( "COM" ) || stem.startsWith( "LPT" ) ) && stem.at( 3 ).isDigit();
    if ( name.isEmpty() || devices.contains( stem ) || isPort ) {
        name.prepend( '_' );
    }
    return name;
}

QStringList exportPath( const QTreeWidgetItem * item )
{
    QStringList path;
    for ( ; item != nullptr; item = item->parent() ) {
        path.prepend( uniqueName( item ) );
    }
    return path;
}
