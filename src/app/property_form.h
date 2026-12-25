#pragma once

#include <vector>

#include <QString>

#include "h2core/asset.h"

class QFormLayout;

// Lists are joined with the given separator.
QString propertyText( const h2::Property & property, const QString & separator );

// Replaces all rows of a form by the given properties.
void fillForm( QFormLayout * form, const std::vector<h2::Property> & properties, const QString & separator );
