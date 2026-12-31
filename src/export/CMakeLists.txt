add_library(h2export STATIC
  include/h2export/asset_export.h
  include/h2export/export_options.h
  include/h2export/image_export.h
  include/h2export/map_export.h
  include/h2export/media_export.h
  include/h2export/unit_export.h
  asset_export.cpp
  export_names.h
  file_io.h
  image_export.cpp
  json_writer.h
  map_export.cpp
  map_sheets.cpp
  map_sheets.h
  media_export.cpp
  property_json.h
  sprite_sheet.cpp
  sprite_sheet.h
  tiled_map.cpp
  unit_export.cpp)

target_include_directories(h2export PUBLIC include)
target_link_libraries(h2export PUBLIC h2core PRIVATE ZLIB::ZLIB h2_warnings)
