#pragma once

class QString;
class QTreeWidget;

// Shows the items that match, everything in groups that match, and the groups around them. Hides all others.
// Only items of type 'groupType', and those that contain items of type 'subgroupType', are searched for matching children.
void filterTree( QTreeWidget * tree, const QString & text, int groupType, int subgroupType );
