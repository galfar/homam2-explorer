add_library(h2core STATIC
  include/h2core/agg_archive.h
  include/h2core/asset.h
  include/h2core/catalog.h
  include/h2core/engine.h
  include/h2core/fheroes2_folder.h
  include/h2core/game_data.h
  include/h2core/image.h
  include/h2core/map.h
  include/h2core/map_painter.h
  include/h2core/media.h
  include/h2core/sequence.h
  include/h2core/sprite_cache.h
  include/h2core/unit.h
  agg_archive.cpp
  artifact.cpp
  asset.cpp
  catalog.cpp
  cd_image.cpp
  engine.cpp
  fheroes2_folder.cpp
  files.cpp
  game_data.cpp
  image_decoder.cpp
  map.cpp
  map_fh2m.cpp
  map_info.cpp
  map_mp2.cpp
  map_object.cpp
  map_painter.cpp
  media.cpp
  music.cpp
  picture.cpp
  sequence.cpp
  spell.cpp
  sprite_cache.cpp
  unit.cpp
  video.cpp)

target_include_directories(h2core PUBLIC include)

# PRIVATE keeps fheroes2 headers away from everything that uses h2core.
target_link_libraries(h2core PRIVATE fheroes2 h2_warnings)
