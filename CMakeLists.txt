cmake_minimum_required(VERSION 3.24)
project(FollowerSafeFire VERSION 1.1.0 LANGUAGES CXX RC)

set(COMMONLIB_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/extern/CommonLibSSE-NG"
    CACHE PATH "Path to the CommonLibSSE NG source tree")
if(NOT EXISTS "${COMMONLIB_SOURCE}/CMakeLists.txt")
    message(FATAL_ERROR
        "CommonLibSSE NG not found at '${COMMONLIB_SOURCE}'. "
        "Clone CommonLibSSE NG into extern/CommonLibSSE-NG or pass -DCOMMONLIB_SOURCE=<path>.")
endif()
set(BUILD_TESTS OFF CACHE BOOL "Build CommonLibSSE NG tests")
set(COMMONLIB_PREBUILT_MULTICONFIG ON CACHE BOOL "Allow the release library with a multi-config generator")
add_subdirectory("${COMMONLIB_SOURCE}" CommonLibSSE EXCLUDE_FROM_ALL)

find_path(DETOURS_INCLUDE_DIR detours/detours.h REQUIRED)
find_library(DETOURS_LIBRARY detours REQUIRED)
add_library(SiteFinder STATIC src/Sites.cpp)
target_compile_features(SiteFinder PUBLIC cxx_std_23)
target_compile_options(SiteFinder PRIVATE /W4 /utf-8 /EHsc)
target_include_directories(SiteFinder PRIVATE "${DETOURS_INCLUDE_DIR}" PUBLIC src)
target_link_libraries(SiteFinder PUBLIC CommonLibSSE::CommonLibSSE PRIVATE "${DETOURS_LIBRARY}")

add_library(FollowerSafeFire SHARED src/Plugin.cpp src/Settings.cpp src/Notices.rc)
target_compile_features(FollowerSafeFire PRIVATE cxx_std_23)
target_compile_options(FollowerSafeFire PRIVATE /W4 /utf-8 /EHsc)
target_link_libraries(FollowerSafeFire PRIVATE SiteFinder)

include(CTest)
if(BUILD_TESTING)
    add_executable(PolicyTest tests/PolicyTest.cpp src/Settings.cpp)
    target_compile_features(PolicyTest PRIVATE cxx_std_23)
    target_compile_options(PolicyTest PRIVATE /utf-8 /EHsc)
    target_link_libraries(PolicyTest PRIVATE CommonLibSSE::CommonLibSSE)
    target_include_directories(PolicyTest PRIVATE src)
    add_test(NAME policy COMMAND PolicyTest)

    add_executable(SiteTest tests/SiteTest.cpp)
    target_compile_definitions(SiteTest PRIVATE ENABLE_COMMONLIBSSE_TESTING)
    target_compile_options(SiteTest PRIVATE /utf-8 /EHsc)
    target_link_libraries(SiteTest PRIVATE SiteFinder)
endif()
install(TARGETS FollowerSafeFire RUNTIME DESTINATION SKSE/Plugins)

set(DIST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dist" CACHE PATH "Release archive directory")
set(archive "${DIST_DIR}/FollowerSafeFire-${PROJECT_VERSION}")
set(stage "${CMAKE_CURRENT_BINARY_DIR}/package")
add_custom_target(dist
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${DIST_DIR}" "${stage}/SKSE/Plugins"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:FollowerSafeFire>" "${stage}/SKSE/Plugins/FollowerSafeFire.dll"
    COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/COPYING" "${stage}/LICENSE.txt"
    COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/README.md" "${stage}/README.txt"
    COMMAND "${CMAKE_COMMAND}" -E chdir "${stage}" "${CMAKE_COMMAND}" -E tar cf
        "${archive}-SE-AE.zip" --format=zip
        SKSE/Plugins/FollowerSafeFire.dll LICENSE.txt README.txt
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS FollowerSafeFire
    VERBATIM)
