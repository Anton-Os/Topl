# -------------- Submodule Sources ------------- #
# Geometron and Soundscape are compiled here from their submodule sources, nothing is generated or installed inside the submodules

set(GEOMETRON_DIR "${CMAKE_SOURCE_DIR}/Geometron")
set(geometron_dirs ${GEOMETRON_DIR}/core ${GEOMETRON_DIR}/plugin ${GEOMETRON_DIR}/support) # meshes, plugins, and vectors with physics
set(geometron_prelude "${CMAKE_SOURCE_DIR}/support/geometron_def.h")

# Adds the Geometron headers and reads support/geometron_def.h ahead of each C++ source, see that file for the reason
function(topl_use_geometron target)
    target_include_directories(${target} PRIVATE ${geometron_dirs})
    if(MSVC)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/FI${geometron_prelude}>")
    else()
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-include${geometron_prelude}>")
    endif()
endfunction()

if(NOT DEFINED IGNORE_NATIVELIBS)

if(UNIX) # Unix Specific
    include(FindX11)
endif()

# -------------- Core Library ------------- #

list(APPEND support_src
    support/IO.cpp
    support/Controls.cpp
    support/Timer.cpp
    support/Platform.cpp
    # core/File3D.cpp
)

list(APPEND core_src
    core/Topl_Renderer.cpp
    core/Topl_Scene.cpp
    core/Topl_Timeline.cpp
)

if(SUPPORT_PHYSICS)
    list(APPEND core_src core/Topl_Scene_Physics.cpp)
endif()

add_library(CORELIB # SHARED # Core Library
    ${support_src}
    ${core_src}
)

target_include_directories(CORELIB PRIVATE core support shaders)
topl_use_geometron(CORELIB)
set_target_properties(CORELIB PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS ON)
set_target_properties(CORELIB PROPERTIES FOLDER "Libraries")
target_include_directories(CORELIB
    INTERFACE
    $<BUILD_INTERFACE:${interfaceHeaders}>
    $<INSTALL_INTERFACE:include/Topl>
)

if(WIN32)
    target_sources(CORELIB PRIVATE "${RESOURCE_FILE}") # resource file compilation
elseif(UNIX AND NOT APPLE) # Unix Specific
    target_link_libraries(CORELIB PUBLIC ${X11_LIBRARIES})
endif()

if(SUPPORT_TEXTURES AND Rasteron_FOUND) # linking CORELIB to Rasteron
    target_link_libraries(CORELIB PUBLIC Rasteron)
endif()

if(SUPPORT_AUDIO)
    target_include_directories(CORELIB PRIVATE ${miniaudio_h})
    target_link_libraries(CORELIB PUBLIC ${miniaudio_lib})
    target_include_directories(CORELIB PUBLIC ${EXTERNAL_PROJ_DIR}/kissfft/src) # for header only build
endif()
endif() # IGORE_NATIVELIBS

# -------------- Geometry Library ------------- #
# GEOLIB is built from Geometron, the form plugin needs no external library and the model plugin needs Assimp

list(APPEND geometry_src
    # core
    ${GEOMETRON_DIR}/core/Geo_Vertex.cpp
    ${GEOMETRON_DIR}/core/Geo_Mesh.cpp
    ${GEOMETRON_DIR}/core/meshes/Geo_Surface.cpp
    ${GEOMETRON_DIR}/core/meshes/Geo_Volume.cpp
    ${GEOMETRON_DIR}/core/meshes/Geo_Cone.cpp
    ${GEOMETRON_DIR}/core/meshes/Geo_Orboid.cpp
    # forms
    ${GEOMETRON_DIR}/plugin/form/Geo_Freeform.cpp
    ${GEOMETRON_DIR}/plugin/form/Geo_Voxelform.cpp
    ${GEOMETRON_DIR}/plugin/form/Geo_Composite.cpp
    ${GEOMETRON_DIR}/plugin/form/Geo_Recursive.cpp
)
if(SUPPORT_MODELS AND Assimp_FOUND)
    list(APPEND geometry_src ${GEOMETRON_DIR}/plugin/model/Geo_Model_Node.cpp)
endif()

add_library(GEOLIB SHARED ${geometry_src}) # Geometry Library
target_include_directories(GEOLIB PRIVATE core support shaders)
topl_use_geometron(GEOLIB)
set_target_properties(GEOLIB PROPERTIES FOLDER "Libraries")
target_include_directories(GEOLIB INTERFACE
    $<BUILD_INTERFACE:${interfaceHeaders}>
    $<INSTALL_INTERFACE:include/Topl>
)
if(SUPPORT_TEXTURES AND Rasteron_FOUND) # support_def.h includes Rasteron headers
    target_link_libraries(GEOLIB PRIVATE Rasteron)
endif()

if(SUPPORT_MODELS AND Assimp_FOUND) # linking targets to Assimp
   # target_link_libraries(GEOLIB PUBLIC assimp::assimp ${irrXML_lib} ${zlib_lib}) # for release build
   target_link_libraries(GEOLIB PUBLIC assimp::assimp ${irrXMLd_lib} ${zlibd_lib}) # for debug build
   if(WIN32)
        set(zlib_lib "${CMAKE_INSTALL_PREFIX}/lib/zlibstatic.lib") # locating release lib
        set(zlibd_lib "${CMAKE_INSTALL_PREFIX}/lib/zlibstaticd.lib") # locating debug lib
        message("Assimp libraries zlib set to ${zlibd_lib}") # irrXML set to ${irrXMLd_lib}")

        target_link_libraries(GEOLIB PUBLIC ${zlibd_lib}) # for debug build
    elseif(UNIX AND NOT APPLE) # Unix Specific
        find_package(ZLIB)
        message("Assimp libraries zlib set to ${ZLIB_LIBRARIES}") # , irrXML set to ${irrXML_lib}")

        target_link_libraries(GEOLIB PUBLIC ${ZLIB_LIBRARIES}) # ${irrXML_lib})
    endif()
endif()

# -------------- Audio Library ------------- #
# SDLIB is built from Soundscape against the miniaudio and kissfft fetched in externalTargets.cmake.
# Its support_def.h is generated into the build tree, since the Soundscape build would write it into the submodule

if(SUPPORT_AUDIO AND NOT DEFINED IGNORE_EXTLIBS)
    set(SOUNDSCAPE_DIR "${CMAKE_SOURCE_DIR}/Soundscape")
    set(soundscape_generated "${CMAKE_BINARY_DIR}/generated/Soundscape")

    function(configure_soundscape) # variables set here stay inside the function
        set(ASSETS_DIR "${SOUNDSCAPE_DIR}/assets/")
        set(SD_ENABLE_MIDI FALSE)
        configure_file("${SOUNDSCAPE_DIR}/support/support_def.h.in" "${soundscape_generated}/support_def.h")
    endfunction()
    configure_soundscape()

    set_source_files_properties(${kissfft_src} PROPERTIES GENERATED TRUE) # downloaded by the kissfft target
    add_library(SDLIB STATIC
        ${SOUNDSCAPE_DIR}/core/Processing.c
        ${SOUNDSCAPE_DIR}/core/Banding.c
        ${SOUNDSCAPE_DIR}/core/Streaming.c
        ${kissfft_src}
    )
    # Soundscape.h includes "support_def.h", which resolves to the generated header here. Topl sources find their own
    # support_def.h first, which is harmless because Soundscape.h itself needs nothing from it
    target_include_directories(SDLIB PUBLIC
        ${SOUNDSCAPE_DIR}/core
        ${soundscape_generated}
        ${CMAKE_INSTALL_PREFIX}/include # miniaudio/miniaudio.h
        ${EXTERNAL_PROJ_DIR}/kissfft/src # kissfft/kiss_fft.h
    )
    target_link_libraries(SDLIB PUBLIC ${miniaudio_lib})
    set_target_properties(SDLIB PROPERTIES C_STANDARD 99 FOLDER "Libraries")
    add_dependencies(SDLIB miniaudio kissfft) # externals build first
    if(MSVC)
        target_compile_definitions(SDLIB PRIVATE _CRT_SECURE_NO_WARNINGS)
    elseif(UNIX)
        find_package(Threads REQUIRED)
        target_link_libraries(SDLIB PUBLIC ${CMAKE_THREAD_LIBS_INIT} ${CMAKE_DL_LIBS} m)
    endif()
endif()
