find_package(PkgConfig REQUIRED)
find_package(WPEFramework REQUIRED)
add_library(XrMediaPlayer
    XrMediaPlayer.cpp)

target_include_directories(XrMediaPlayer PUBLIC "include")

target_link_libraries(XrMediaPlayer AVSCommon)
