# Rebel portable platform layer: Win32 / DirectX / Miles / Bink replacements
# used when REBEL_PORTABLE is on (Emscripten web build).
file(GLOB REBEL_PLATFORM_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/win32/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/audio/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/gfx/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/input/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/net/vnet.cpp
)
add_library(RebelPlatform STATIC ${REBEL_PLATFORM_SOURCES})
target_include_directories(RebelPlatform
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/compat
    PRIVATE
        ${PROJECT_SOURCE_DIR}/Code/wwlib
        ${PROJECT_SOURCE_DIR}/Code/wwdebug
        ${PROJECT_SOURCE_DIR}/Code/third_party/minimp3
        ${PROJECT_SOURCE_DIR}/Code/third_party/stb
)
if(ANDROID)
    set(CCR_OPENAL_INCLUDE "" CACHE PATH "Directory containing AL/al.h")
    set(CCR_STB_INCLUDE "" CACHE PATH "Directory containing stb_truetype.h")
    if(CCR_OPENAL_SOURCE)
        # Headers that match the OpenAL Soft library actually linked.
        target_include_directories(RebelPlatform PRIVATE ${CCR_OPENAL_SOURCE}/include)
    endif()
    target_include_directories(RebelPlatform PRIVATE ${CCR_OPENAL_INCLUDE} ${CCR_STB_INCLUDE})
endif()
# Emscripten's OpenAL is implemented on Web Audio.
if(ANDROID)
    if(TARGET OpenAL)
        set(CCR_OPENAL_LIB OpenAL) # built from CCR_OPENAL_SOURCE (top-level CMakeLists)
    else()
        set(CCR_OPENAL_LIB openal)
    endif()
    # File-only checks never pull the audio object out of the static archive.
    target_link_libraries(RebelPlatform INTERFACE "$<$<NOT:$<BOOL:$<TARGET_PROPERTY:CCR_FILE_CHECK>>>:${CCR_OPENAL_LIB}>")
else()
    target_link_options(RebelPlatform INTERFACE -lopenal)
endif()

# Route every libc path entry point through Rebel_Resolve_Path (path_resolve.cpp).
set(REBEL_WRAPPED_PATH_FUNCS fopen freopen open stat lstat access opendir mkdir rmdir unlink remove rename chdir truncate)
foreach(_fn ${REBEL_WRAPPED_PATH_FUNCS})
    target_link_options(RebelPlatform INTERFACE "LINKER:--wrap=${_fn}")
endforeach()
# Datagram sockets go to the virtual network (net/vnet.cpp).
foreach(_fn socket bind sendto recvfrom setsockopt getsockopt getsockname gethostname gethostbyname)
    target_link_options(RebelPlatform INTERFACE "LINKER:--wrap=${_fn}")
endforeach()

if(ANDROID)
    add_executable(ccr_mix_check EXCLUDE_FROM_ALL tests/ccr_mix_check.cpp)
    target_link_libraries(ccr_mix_check PRIVATE WWLib WWDebug RebelPlatform)
    # The checks use no audio: --as-needed keeps libopenal.so (linked by
    # RebelPlatform) out of DT_NEEDED so they run alone from /data/local/tmp.
    target_link_options(ccr_mix_check PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,--as-needed")
    set_property(TARGET ccr_mix_check PROPERTY CCR_FILE_CHECK TRUE)
    add_executable(ccr_chunk_check EXCLUDE_FROM_ALL tests/ccr_chunk_check.cpp)
    target_link_libraries(ccr_chunk_check PRIVATE WWLib WWDebug RebelPlatform)
    target_link_options(ccr_chunk_check PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,--as-needed")
endif()

if(NOT EMSCRIPTEN)
    return()
endif()

# Node-run smoke tests against a real Renegade install (REBEL_GAME_DIR).
add_executable(rebel_mix_smoke tests/mix_smoke.cpp)
target_link_libraries(rebel_mix_smoke PRIVATE WWLib WWDebug RebelPlatform)
target_link_options(rebel_mix_smoke PRIVATE -lnodefs.js -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1 -sENVIRONMENT=node,worker)
add_executable(rebel_audio_smoke tests/audio_smoke.cpp)
target_link_libraries(rebel_audio_smoke PRIVATE WWLib WWDebug RebelPlatform)
target_link_options(rebel_audio_smoke PRIVATE -lnodefs.js -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1 -sENVIRONMENT=node,worker)
add_executable(rebel_tdb_smoke tests/tdb_smoke.cpp)
target_link_libraries(rebel_tdb_smoke PRIVATE WWTranslateDb WWSaveLoad WWLib WWDebug WWMath RebelPlatform)
target_include_directories(rebel_tdb_smoke PRIVATE ${PROJECT_SOURCE_DIR}/Code/WWTranslateDb ${PROJECT_SOURCE_DIR}/Code/WWSaveLoad ${PROJECT_SOURCE_DIR}/Code/WWMath)
target_link_options(rebel_tdb_smoke PRIVATE -lnodefs.js -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1 -sENVIRONMENT=node,worker)
add_executable(rebel_w3d_struct_check tests/w3d_struct_check.cpp)
target_link_libraries(rebel_w3d_struct_check PRIVATE WW3D2 WWAudio WWSaveLoad WWLib WWDebug WWMath RebelPlatform)
target_include_directories(rebel_w3d_struct_check PRIVATE ${PROJECT_SOURCE_DIR}/Code/WW3D2 ${PROJECT_SOURCE_DIR}/Code/WWMath)
target_link_options(rebel_w3d_struct_check PRIVATE -lnodefs.js -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1 -sENVIRONMENT=node,worker)
