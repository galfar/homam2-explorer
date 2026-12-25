#pragma once

#include <vector>

#include <QAbstractListModel>
#include <QListView>
#include <QString>

class ImageStore;

struct GalleryItem
{
    QString title;
    QString file; // empty for a folder without images of its own
    int frame = -1; // -1 for the most representative frame of the file
};

class GalleryModel : public QAbstractListModel
{
    Q_OBJECT

public:
    using QAbstractListModel::QAbstractListModel;

    void setStore( ImageStore * store );
    void setItems( std::vector<GalleryItem> items );

    int rowCount( const QModelIndex & parent = {} ) const override;

    // The image is loaded when the view asks for Qt::DecorationRole, so only visible items cost time.
    QVariant data( const QModelIndex & index, int role ) const override;

private:
    ImageStore * _store = nullptr;
    std::vector<GalleryItem> _items;
};

// A scrollable grid of thumbnails.
class Gallery : public QListView
{
    Q_OBJECT

public:
    explicit Gallery( QWidget * parent = nullptr );

    void setStore( ImageStore * store );
    void setItems( std::vector<GalleryItem> items );
    void setThumbnailSize( int pixels );

private:
    GalleryModel * _model;
};
