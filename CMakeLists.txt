# ESP-IDF project file. The two lines below must stay in this order.
cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Build only the components that main (and its dependencies) actually require.
idf_build_set_property(MINIMAL_BUILD ON)

# Version shown on the About page (PROJECT_VER, read by project() below): the newest release tag
# or else the commit hash, "-dirty" with uncommitted changes. The wom-validator tag marks archived
# code, not a release. Taken when CMake configures the build (idf.py reconfigure refreshes it).
execute_process(COMMAND git describe --always --dirty --exclude wom-validator
                WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                OUTPUT_VARIABLE PROJECT_VER
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)

# The turned picture's build has a project name of its own: its files are named after it, and the
# portal's update refuses an image of the other build (Portal.cpp compares the names). The option is
# not known before project(), so the name follows the list given with -D SDKCONFIG_DEFAULTS.
if("${SDKCONFIG_DEFAULTS}" MATCHES "configs/landscape")
    project(astronomical_watch_landscape)
else()
    project(astronomical_watch)
endif()

# An sdkconfig of the other build in the directory: stop rather than give a wrong name.
idf_build_get_property(sdkconfig_cmake SDKCONFIG_CMAKE)
include(${sdkconfig_cmake})
if(CONFIG_WATCH_LANDSCAPE AND NOT CMAKE_PROJECT_NAME STREQUAL "astronomical_watch_landscape"
   OR NOT CONFIG_WATCH_LANDSCAPE AND NOT CMAKE_PROJECT_NAME STREQUAL "astronomical_watch")
    message(FATAL_ERROR "CONFIG_WATCH_LANDSCAPE of this build's sdkconfig and SDKCONFIG_DEFAULTS disagree")
endif()
