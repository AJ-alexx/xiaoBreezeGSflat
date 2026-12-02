idf_component_register(SRCS "widget_svg.cpp" INCLUDE_DIRS ".")
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

include(FetchContent)
set(LUNASVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LUNASVG_DISABLE_LOAD_SYSTEM_FONTS ON CACHE BOOL "" FORCE)
set(PLUTOVG_DISABLE_FONT_FACE_CACHE_LOAD ON CACHE BOOL "" FORCE)
FetchContent_Declare(lunasvg
    GIT_REPOSITORY https://github.com/sammycage/lunasvg.git
    GIT_TAG 83c58df8103dc7dca423dfd824992af94d49bed6
    GIT_SUBMODULES plutovg
    GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(lunasvg)
target_link_libraries(${COMPONENT_LIB} PRIVATE lunasvg)
target_add_binary_data(${COMPONENT_LIB} "fonts/FlatWidgetSans-Regular.ttf" BINARY)
target_add_binary_data(${COMPONENT_LIB} "fonts/FlatWidgetSans-Bold.ttf" BINARY)
