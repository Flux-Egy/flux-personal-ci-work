# Pure-C++ UTF-8 and bidirectional text implementation for GeneralsX / Android.
# Implements the ICU/utf8.h and ICU/bidi.h contracts without external icu4c data.

add_library(deps_icu STATIC
    ICU/bidi.cpp
    ICU/bidi.h
    ICU/utf8.cpp
    ICU/utf8.h
)

target_include_directories(deps_icu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deps_icu PRIVATE stlport)
