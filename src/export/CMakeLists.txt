add_library(h2export STATIC
  include/h2export/image_export.h
  image_export.cpp)

target_include_directories(h2export PUBLIC include)
target_link_libraries(h2export PUBLIC h2core PRIVATE ZLIB::ZLIB h2_warnings)
