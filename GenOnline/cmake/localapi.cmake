# Wire schema of the live stats frames (GeneralsOnline genonline-client rc.4, GenOnline/cmake/localapi.cmake).
# The code is generated at build time with the protoc and libprotobuf that GameNetworkingSockets uses, in its own
# library so it stays out of the engine PCH. Call it from the directory of the game engine target.
# GeneralsX @build Flux Build 05/12/2026 copied for the GO port; on POSIX the local API pipe does not start,
# but its sources are compiled, so they need the generated LocalApi.pb.h.
macro(genonline_localapi_proto proto_target gameengine_target)
    find_package(Protobuf CONFIG REQUIRED)
    # GeneralsX @build Flux Build 05/12/2026 GO port: an Android build cross-compiles, protoc must be the host's. vcpkg
    # installs it with the host triplet; if the package names no protoc target, it is looked up there.
    set(_flux_protoc_arg)
    if(NOT TARGET protobuf::protoc)
        find_program(FLUX_GENONLINE_PROTOC protoc
            HINTS "${VCPKG_INSTALLED_DIR}/${VCPKG_HOST_TRIPLET}/tools/protobuf"
            REQUIRED)
        set(_flux_protoc_arg PROTOC_EXE ${FLUX_GENONLINE_PROTOC})
    endif()
    add_library(${proto_target} STATIC)
    protobuf_generate(
        TARGET ${proto_target}
        ${_flux_protoc_arg}
        LANGUAGE cpp
        PROTOS ${CMAKE_SOURCE_DIR}/Core/GameEngine/Source/Common/LocalApi.proto
        IMPORT_DIRS ${CMAKE_SOURCE_DIR}/Core/GameEngine/Source/Common
        PROTOC_OUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/LocalApiProto
    )
    target_include_directories(${proto_target} PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/LocalApiProto)
    target_link_libraries(${proto_target} PUBLIC protobuf::libprotobuf)
    target_link_libraries(${gameengine_target} PUBLIC ${proto_target})
endmacro()
