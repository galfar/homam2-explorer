#include "tree_filter.h"

#include <QString>
#include <QTreeWidget>

namespace
{
    bool update( QTreeWidgetItem * item, const QString & text, const int groupType, const bool parentMatches )
    {
        const bool matches = parentMatches || item->text( 0 ).contains( text, Qt::CaseInsensitive );
        bool visible = matches;
        if ( item->type() == groupType ) {
            for ( int i = 0; i < item->childCount(); ++i ) {
                visible = update( item->child( i ), text, groupType, matches ) || visible;
            }
            if ( !text.isEmpty() && visible ) {
                item->setExpanded( true );
            }
        }
        item->setHidden( !visible );
        return visible;
    }
}

void filterTree( QTreeWidget * tree, const QString & text, const int groupType )
{
    for ( int i = 0; i < tree->topLevelItemCount(); ++i ) {
        update( tree->topLevelItem( i ), text, groupType, false );
    }
}
