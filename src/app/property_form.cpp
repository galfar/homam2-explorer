#include "property_form.h"

#include <string>
#include <variant>

#include <QFormLayout>
#include <QLabel>

QString propertyText( const h2::Property & property, const QString & separator )
{
    if ( const int * number = std::get_if<int>( &property.value ) ) {
        return QString::number( *number );
    }
    if ( const std::string * text = std::get_if<std::string>( &property.value ) ) {
        return QString::fromStdString( *text );
    }
    QStringList parts;
    for ( const std::string & part : std::get<std::vector<std::string>>( property.value ) ) {
        parts << QString::fromStdString( part );
    }
    return parts.join( separator );
}

void fillForm( QFormLayout * form, const std::vector<h2::Property> & properties, const QString & separator )
{
    while ( form->rowCount() > 0 ) {
        form->removeRow( 0 );
    }
    for ( const h2::Property & property : properties ) {
        auto * value = new QLabel( propertyText( property, separator ) );
        // Texts from map files must not be taken for HTML.
        value->setTextFormat( Qt::PlainText );
        value->setWordWrap( true );
        value->setTextInteractionFlags( Qt::TextSelectableByMouse );
        form->addRow( QString::fromStdString( property.name ), value );
    }
}
