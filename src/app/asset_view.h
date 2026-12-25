#pragma once

#include <QTimer>
#include <QWidget>

#include "h2core/asset.h"

class ImageStore;
class ImageView;
class QComboBox;
class QFormLayout;
class QLabel;

// Shows the pictures of an asset, which can be animated, next to its description and properties.
class AssetView : public QWidget
{
    Q_OBJECT

public:
    explicit AssetView( QWidget * parent = nullptr );

    // The store and the asset must outlive the view or the next call of this function or clear().
    void setAsset( ImageStore & store, const h2::Asset & asset );

    void clear();

    ImageView * imageView() const
    {
        return _image;
    }

protected:
    void showEvent( QShowEvent * event ) override;
    void hideEvent( QHideEvent * event ) override;

private:
    void showPicture();
    void updateTimer();

    ImageStore * _store = nullptr;
    const h2::Asset * _asset = nullptr;
    int _step = 0;
    QTimer _timer;

    QLabel * _title;
    QComboBox * _pictures;
    ImageView * _image;
    QLabel * _error;
    QLabel * _description;
    QFormLayout * _properties;
};
