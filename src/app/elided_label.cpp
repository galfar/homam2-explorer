#include "elided_label.h"

#include <QPainter>
#include <QStyle>

ElidedLabel::ElidedLabel( QWidget * parent )
    : QLabel( parent )
{
    setTextFormat( Qt::PlainText );
    // Takes the room there is, but does not ask for more.
    setSizePolicy( QSizePolicy::Ignored, QSizePolicy::Preferred );
}

QString ElidedLabel::shownText() const
{
    return fontMetrics().elidedText( text(), Qt::ElideMiddle, contentsRect().width() );
}

QSize ElidedLabel::minimumSizeHint() const
{
    return { 0, QLabel::minimumSizeHint().height() };
}

void ElidedLabel::paintEvent( QPaintEvent * )
{
    QPainter painter( this );
    style()->drawItemText( &painter, contentsRect(), static_cast<int>( alignment() ) | Qt::TextSingleLine, palette(), isEnabled(), shownText(), foregroundRole() );
}
