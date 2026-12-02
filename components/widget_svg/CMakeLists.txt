idf_component_register(SRCS "widget_svg.cpp" INCLUDE_DIRS ".")
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

include(FetchContent)
# Populate only: desktop install/export rules cannot export IDF's dependencies.
FetchContent_Declare(lunasvg
    GIT_REPOSITORY https://github.com/sammycage/lunasvg.git
    GIT_TAG 83c58df8103dc7dca423dfd824992af94d49bed6
    GIT_SUBMODULES plutovg
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR esp-idf
)
FetchContent_MakeAvailable(lunasvg)
file(GLOB lunasvg_sources "${lunasvg_SOURCE_DIR}/source/*.cpp")
file(GLOB plutovg_sources "${lunasvg_SOURCE_DIR}/plutovg/source/*.c")
# Xtensa's uint32_t is unsigned long; PlutoVG's pixel API uses unsigned int.
file(READ "${lunasvg_SOURCE_DIR}/plutovg/source/plutovg-blend.c" plutovg_blend)
string(REPLACE "uint32_t" "unsigned int" plutovg_blend "${plutovg_blend}")
string(PREPEND plutovg_blend "_Static_assert(sizeof(unsigned int) == 4, \"PlutoVG needs 32-bit pixels\");\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/plutovg-blend.c" "${plutovg_blend}")
list(REMOVE_ITEM plutovg_sources "${lunasvg_SOURCE_DIR}/plutovg/source/plutovg-blend.c")
list(APPEND plutovg_sources "${CMAKE_CURRENT_BINARY_DIR}/plutovg-blend.c")
file(READ "${lunasvg_SOURCE_DIR}/plutovg/source/plutovg-paint.c" plutovg_paint)
string(REPLACE "isxdigit(*it)" "isxdigit((unsigned char)*it)" plutovg_paint "${plutovg_paint}")
string(REPLACE "isalpha(*it)" "isalpha((unsigned char)*it)" plutovg_paint "${plutovg_paint}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/plutovg-paint.c" "${plutovg_paint}")
list(REMOVE_ITEM plutovg_sources "${lunasvg_SOURCE_DIR}/plutovg/source/plutovg-paint.c")
list(APPEND plutovg_sources "${CMAKE_CURRENT_BINARY_DIR}/plutovg-paint.c")
add_library(plutovg STATIC ${plutovg_sources})
target_include_directories(plutovg PUBLIC "${lunasvg_SOURCE_DIR}/plutovg/include")
target_include_directories(plutovg PRIVATE "${lunasvg_SOURCE_DIR}/plutovg/source")
target_compile_definitions(plutovg PRIVATE PLUTOVG_BUILD PLUTOVG_DISABLE_FONT_FACE_CACHE_LOAD)
target_compile_definitions(plutovg PUBLIC PLUTOVG_BUILD_STATIC)
set_target_properties(plutovg PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_link_libraries(plutovg PRIVATE m)

add_library(lunasvg STATIC ${lunasvg_sources})
target_include_directories(lunasvg PUBLIC "${lunasvg_SOURCE_DIR}/include")
target_compile_definitions(lunasvg PRIVATE LUNASVG_BUILD LUNASVG_DISABLE_LOAD_SYSTEM_FONTS)
target_compile_definitions(lunasvg PUBLIC LUNASVG_BUILD_STATIC)
set_target_properties(lunasvg PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_link_libraries(lunasvg PRIVATE plutovg)
target_link_libraries(${COMPONENT_LIB} PRIVATE lunasvg)
target_add_binary_data(${COMPONENT_LIB} "fonts/FlatWidgetSans-Regular.ttf" BINARY)
target_add_binary_data(${COMPONENT_LIB} "fonts/FlatWidgetSans-Bold.ttf" BINARY)
