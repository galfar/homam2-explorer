#pragma once

#include <string>

#include "h2export/export_options.h"

namespace h2::detail
{
    // For example "archer-icon.png", or "Units - Knight - Archer - icon.png" with a chosen name. The part can be empty.
    inline std::string exportFileName( const ExportOptions & options, const std::string & id, const std::string & part, const std::string & extension )
    {
        const bool isChosen = !options.name.empty();
        const std::string separator = part.empty() ? "" : isChosen ? " - " : "-";
        return ( isChosen ? options.name : id ) + separator + part + extension;
    }
}
