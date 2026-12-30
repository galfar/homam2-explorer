#pragma once

#include <QLabel>

// Shows one line of text. If there is not enough room, the middle is left out, so that a path keeps its start and its end.
class ElidedLabel : public QLabel
{
    Q_OBJECT

public:
    explicit ElidedLabel( QWidget * parent = nullptr );

    // What fits. text() is always complete.
    QString shownText() const;

    QSize minimumSizeHint() const override;

protected:
    void paintEvent( QPaintEvent * event ) override;
};
