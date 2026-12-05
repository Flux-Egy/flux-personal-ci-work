# GeneralsX @build Flux Build 05/12/2026 GO port: Flux's version of GeneralsOnline's
# GenOnline/cmake/zerohour-gameengine.cmake (genonline-client v2026.11.0-rc.4 + POSIX PRs #3-#13),
# merged with the dependency part of GO's core-gameengine.cmake. Included by
# GeneralsMD/Code/GameEngine/CMakeLists.txt after its source list and before z_gameengine exists.
#
# FLUX_GENONLINE (set in core-gameengine.cmake, default: ANDROID) switches Zero Hour from the old
# GeneralsOnline port (GameNetwork/GeneralsOnline, GENERALS_ONLINE, api.playgenerals.online) to
# GeneralsOnline's current client code (GENONLINE, the new GO service).

if(NOT FLUX_GENONLINE)
    return()
endif()

include(${CMAKE_SOURCE_DIR}/GenOnline/cmake/localapi.cmake)

# GO's Core sources (collected in core-gameengine.cmake) go into the Zero Hour engine only.
# GeneralsX @build Flux Build 05/12/2026 read from the global property: core-gameengine.cmake runs in another directory scope.
get_property(FLUX_GENONLINE_CORE_SRC GLOBAL PROPERTY FLUX_GENONLINE_CORE_SRC)
if(NOT FLUX_GENONLINE_CORE_SRC)
    message(FATAL_ERROR "FLUX_GENONLINE is on but GenOnline/cmake/core-gameengine.cmake gave no GO sources")
endif()
list(APPEND GAMEENGINE_SRC ${FLUX_GENONLINE_CORE_SRC})

# The old GeneralsOnline port and v1.5's early copies of GO pieces give way to GO's own code.
list(FILTER GAMEENGINE_SRC EXCLUDE REGEX "GameNetwork/GeneralsOnline/.*\\.cpp$")
list(REMOVE_ITEM GAMEENGINE_SRC
    Include/Common/StatsExporter.h
    Source/Common/StatsExporter.cpp
)
# GeneralsX @build Flux Build 05/12/2026 GO port: the old online menus are GO's versions in a GO build (GenOnline/menus).
# Flux's own copies stay for builds without FLUX_GENONLINE; their Android fixes come back to GO's copies in phases 3 to 5.
set(_flux_go_menus
    WOLBuddyOverlay WOLGameSetupMenu WOLWelcomeMenu WOLLobbyMenu
    WOLLoginMenu WOLQuickMatchMenu WOLMapSelectMenu WOLLadderScreen
    PopupJoinGame
)
foreach(_menu IN LISTS _flux_go_menus)
    list(REMOVE_ITEM GAMEENGINE_SRC Source/GameClient/GUI/GUICallbacks/Menus/${_menu}.cpp)
    list(APPEND GAMEENGINE_SRC ${CMAKE_SOURCE_DIR}/GenOnline/menus/${_menu}.cpp)
endforeach()
# GeneralsX @build Flux Build 05/12/2026 GO port: v1.5's profile badge, communicator and welcome dashboard run on the old
# GeneralsOnline port and are called only from Flux's WOL menus above, so a GO build leaves them out; GO's own
# GenOnlineUserSection / GenOnlineCommunicator / GenOnlineWelcomeMenu (in FLUX_GENONLINE_CORE_SRC) take their place.
list(REMOVE_ITEM GAMEENGINE_SRC
    Include/GameClient/GXUserSection.h
    Include/GameClient/GXCommunicator.h
    Include/GameClient/GXWelcomePanel.h
    Source/GameClient/GUI/GUICallbacks/Menus/GXUserSection.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GXCommunicator.cpp
    Source/GameClient/GUI/GUICallbacks/Menus/GXWelcomePanel.cpp
)

# GO's list already has the GNS peer transport sources; the old block below must not add them again.
set(GENERALS_ONLINE_ENABLE_P2P_TRANSPORT OFF)

# The services the build uses when settings.client.json names none: live, test or dev.
# Flux moves to GO's new service, which runs as "test" (api-test.generals.online) until GO's launch.
set(GENONLINE_ENVIRONMENT "test" CACHE STRING "Default GO services of the build: live, test or dev")
set_property(CACHE GENONLINE_ENVIRONMENT PROPERTY STRINGS live test dev)
if(NOT GENONLINE_ENVIRONMENT MATCHES "^(live|test|dev)$")
    message(FATAL_ERROR "GENONLINE_ENVIRONMENT must be live, test or dev")
endif()
string(TOUPPER "${GENONLINE_ENVIRONMENT}" _flux_go_env_upper)

# GO's client reports its YYYY.MM.PATCH compatibility version (from GitReleaseTag) to the GO service and names its
# data packs with it (genonline_<game>@<version>.gpk). GO takes it from `git describe --match v[0-9]*`; Flux's tags
# are Flux versions, so the build pins the GO release whose client code Flux carries.
set(FLUX_GENONLINE_RELEASE_TAG "v2026.11.0-rc.4" CACHE STRING "GeneralsOnline client release Flux's GO code comes from")

include(${CMAKE_SOURCE_DIR}/GenOnline/cmake/monocypher.cmake)
include(${CMAKE_SOURCE_DIR}/GenOnline/cmake/stb.cmake)

macro(flux_genonline_zerohour_gameengine_targets)
    target_compile_definitions(z_gameengine PUBLIC
        GENONLINE
        GENONLINE_BUILD_ENVIRONMENT_${_flux_go_env_upper}
        GENONLINE_NO_ADAPTIVE_QUALITY
        GENONLINE_NO_DISCORD
    )

    # Zero Hour's text renderer (Core render2dsentence.cpp, built into z_ww3d2) has GO code too; z_ww3d2 does not link
    # z_gameengine, so it gets the switch itself. GO sets GENONLINE for every target; Flux keeps Generals out of it.
    target_compile_definitions(z_ww3d2 PRIVATE GENONLINE)

    target_include_directories(z_gameengine PUBLIC
        ${CMAKE_SOURCE_DIR}/Core/GameEngine/Include/GameNetwork/GenOnline/Vendor/
        ${CMAKE_SOURCE_DIR}/GenOnline/thirdparty/genonline-plugin-sdk/include
        ${CMAKE_SOURCE_DIR}/GenOnline/thirdparty/sentry-stub
    )

    # GO's crash reports (Sentry) are off on POSIX and Flux sends none: the DSN stays empty.
    set(GENONLINE_CRASH_REPORT_CONFIG_DIR "${CMAKE_CURRENT_BINARY_DIR}/GenOnlineCrashReportConfig")
    file(CONFIGURE OUTPUT "${GENONLINE_CRASH_REPORT_CONFIG_DIR}/GenOnlineCrashReportConfig.h"
        CONTENT "#pragma once\n#define GENONLINE_SENTRY_DSN \"\"\n")
    target_include_directories(z_gameengine PUBLIC "${GENONLINE_CRASH_REPORT_CONFIG_DIR}")

    file(CONFIGURE OUTPUT "${GENONLINE_CRASH_REPORT_CONFIG_DIR}/FluxGenOnlineReleaseTag.cpp"
        CONTENT "#include \"gitinfo.h\"\nconst char GitReleaseTag[] = \"${FLUX_GENONLINE_RELEASE_TAG}\";\n")
    target_sources(z_gameengine PRIVATE "${GENONLINE_CRASH_REPORT_CONFIG_DIR}/FluxGenOnlineReleaseTag.cpp")

    # curl, OpenSSL and GameNetworkingSockets are linked by GeneralsMD/Code/GameEngine/CMakeLists.txt already.
    target_link_libraries(z_gameengine PUBLIC monocypher stb)
    # GeneralsX @build Flux Build 05/12/2026 stb is header-only: GO compiles its JPEG/PNG writer once in
    # GameEngineDevice (stb_image_write_impl.cpp); Flux builds that file with GO's engine code (screenshots, CI 12309).
    target_sources(z_gameengine PRIVATE ${CMAKE_SOURCE_DIR}/GenOnline/src/stb_image_write_impl.cpp)

    # GeneralsX @build Flux Build 05/12/2026 every link error in one CI run (lld stops after 20 by default), for whatever
    # links the Zero Hour engine (libmain.so).
    if(ANDROID)
        target_link_options(z_gameengine INTERFACE -Wl,--error-limit=0)
    endif()

    genonline_localapi_proto(z_localapi_proto z_gameengine)
endmacro()

# z_gameengine is created after this point, so this part runs once the directory is done.
cmake_language(DEFER CALL flux_genonline_zerohour_gameengine_targets)
