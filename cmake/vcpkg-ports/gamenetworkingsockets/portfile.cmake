# GeneralsX @build Flux Build 05/12/2026 Overlay port: GeneralsOnline's GNS fork
# (community-outpost/genonline-networkingsockets v1.6.1-1, the version the PC GO client
# ships; its port is GenOnline/cmake/ports/gamenetworkingsockets in genonline-client)
# plus two Android patches. The fork already builds for Android, de-duplicates the
# STUN/TURN server lists and no longer re-queues an unsendable STUN request, so the
# old android-os-check and most of android-ice-stun-spin are gone. Kept:
# android-getlocaladdresses (getifaddrs() on Android, or ICE gathers no candidates) and
# android-stun-udp-only (resolve STUN/TURN hosts for UDP only).
# Earlier history: GeneralsX @build Android port 12/07/2026 overlay of vcpkg's 1.6.0 port.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO community-outpost/genonline-networkingsockets
    REF "v1.6.1-1"
    SHA512 4bdb38aa55e37106245ee9892cde44edcbe03b45abfce3b269bce2b4ef6c68286e147d630c188adb94ac5b735fba537edc51d956696684179b606e0260b2f7bd
    HEAD_REF main
    PATCHES
        android-getlocaladdresses.patch
        android-stun-udp-only.patch
)

vcpkg_check_features(
    OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        ice             ENABLE_ICE
)

# Select static vs dynamic based on the triplet.
if("${VCPKG_LIBRARY_LINKAGE}" STREQUAL "dynamic")
    set(BUILD_SHARED_LIB ON)
    set(BUILD_STATIC_LIB OFF)
else()
    set(BUILD_SHARED_LIB OFF)
    set(BUILD_STATIC_LIB ON)
endif()

# Link the MSVC CRT statically when the CRT linkage is static.
# Not used on non-MSVC platforms; listed in MAYBE_UNUSED_VARIABLES accordingly.
if("${VCPKG_CRT_LINKAGE}" STREQUAL "static")
    set(MSVC_CRT_STATIC ON)
else()
    set(MSVC_CRT_STATIC OFF)
endif()

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DUSE_CRYPTO=OpenSSL
        -DBUILD_STATIC_LIB=${BUILD_STATIC_LIB}
        -DBUILD_SHARED_LIB=${BUILD_SHARED_LIB}
        -DMSVC_CRT_STATIC=${MSVC_CRT_STATIC}
        -DBUILD_TESTS=OFF
        -DBUILD_EXAMPLES=OFF
        -DBUILD_TOOLS=OFF
        ${FEATURE_OPTIONS}
    MAYBE_UNUSED_VARIABLES
        MSVC_CRT_STATIC
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH "lib/cmake/GameNetworkingSockets")
vcpkg_fixup_pkgconfig()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/share")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")

vcpkg_copy_pdbs()
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
