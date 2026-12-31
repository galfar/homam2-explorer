#pragma once

#include <vector>

#include <QTreeWidget>
#include <QWidget>

#include <filesystem>
#include <functional>

#include "export_names.h"
#include "gallery.h"
#include "h2export/export_options.h"

class ImageView;
class QLabel;
class QLineEdit;
class QSplitter;
class QStackedWidget;
class ZoomSlider;

// One tab: a tree of groups and items next to a view of the selected item, or a gallery of what is in the selected group.
class Browser : public QWidget
{
    Q_OBJECT

public:
    enum ItemType
    {
        GroupItem = QTreeWidgetItem::UserType,
        SubgroupItem, // a group inside of an item
        FirstOwnItem // subclasses number their own types from here on
    };

    // Asks where to save the selected item.
    virtual void exportSelection() = 0;

    // The name in 'options' is not used, because each item gets its own. The title of the tab is the title of this window.
    void setExportOptions( ExportNaming naming, const h2::ExportOptions & options );

    QTreeWidget * tree() const
    {
        return _tree;
    }

    // Between the tree and the view.
    QSplitter * splitter() const
    {
        return _splitter;
    }

protected:
    // 'view' shows single items, 'image' is the part of it that the zoom slider controls.
    Browser( QWidget * view, ImageView * image, int treeWidth, QWidget * parent );

    // Calls one of the two functions below. The item is null if nothing is selected.
    virtual void showItem( QTreeWidgetItem * item ) = 0;

    // The gallery items must match visibleChildren() of the selected item, so that a double click finds the right one.
    void showGallery( std::vector<GalleryItem> items, const QString & info );
    void showView( const QString & info );

    // Asks for a folder and calls 'exportItem' for each item, with the folder and the options for it.
    void exportItems( const QString & title, const std::vector<QTreeWidgetItem *> & items,
                      const std::function<void( const QTreeWidgetItem *, const std::filesystem::path &, const h2::ExportOptions & )> & exportItem );

    // For the name of a single file. Empty if files are named after the source.
    QString exportNameOf( const QTreeWidgetItem * item ) const;

    // The children that the filter has not hidden.
    static std::vector<QTreeWidgetItem *> visibleChildren( const QTreeWidgetItem * item );

    // Removes everything that refers to the image store.
    void clearGallery();
    void clearFilter();

    // Applies the filter again, and fills the gallery again if a group is selected. For changed texts in the tree.
    void refresh();

private:
    void applyFilter( const QString & text );
    void openGalleryItem( int row );

    QLineEdit * _filter;
    QTreeWidget * _tree;
    QStackedWidget * _stack;
    Gallery * _gallery;
    QWidget * _view;
    QLabel * _info;
    ZoomSlider * _zoom;
    QSplitter * _splitter;
    ExportNaming _exportNaming = ExportNaming::Source;
    h2::ExportOptions _exportOptions;
};
