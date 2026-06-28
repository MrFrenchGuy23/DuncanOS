# Generate shared Wayland protocol headers
set(WAYLAND_PROTOCOLS_DIR /usr/share/wayland-protocols)
set(GENERATED_PROTOCOL_DIR ${CMAKE_BINARY_DIR}/protocol)
file(MAKE_DIRECTORY ${GENERATED_PROTOCOL_DIR})
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)

set(XDG_SHELL_XML ${WAYLAND_PROTOCOLS_DIR}/stable/xdg-shell/xdg-shell.xml)
set(WLR_LAYER_SHELL_XML ${CMAKE_SOURCE_DIR}/protocol/wlr-layer-shell-unstable-v1.xml)

if(EXISTS ${XDG_SHELL_XML})
    add_custom_command(OUTPUT ${GENERATED_PROTOCOL_DIR}/xdg-shell-protocol.h
        COMMAND ${WAYLAND_SCANNER} server-header ${XDG_SHELL_XML} ${GENERATED_PROTOCOL_DIR}/xdg-shell-protocol.h
        DEPENDS ${XDG_SHELL_XML}
    )
    list(APPEND GENERATED_PROTOCOL_HEADERS ${GENERATED_PROTOCOL_DIR}/xdg-shell-protocol.h)
endif()

if(EXISTS ${WLR_LAYER_SHELL_XML})
    add_custom_command(OUTPUT ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.h
        COMMAND ${WAYLAND_SCANNER} server-header ${WLR_LAYER_SHELL_XML} ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.h
        DEPENDS ${WLR_LAYER_SHELL_XML}
    )
    add_custom_command(OUTPUT ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.c
        COMMAND ${WAYLAND_SCANNER} private-code ${WLR_LAYER_SHELL_XML} ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.c
        DEPENDS ${WLR_LAYER_SHELL_XML}
    )
    add_custom_command(OUTPUT ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.h
        COMMAND ${WAYLAND_SCANNER} client-header ${WLR_LAYER_SHELL_XML} ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.h
        DEPENDS ${WLR_LAYER_SHELL_XML}
    )
    add_custom_command(OUTPUT ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.c
        COMMAND ${WAYLAND_SCANNER} private-code ${WLR_LAYER_SHELL_XML} ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.c
        DEPENDS ${WLR_LAYER_SHELL_XML}
    )
    list(APPEND GENERATED_PROTOCOL_HEADERS ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.h)
    list(APPEND GENERATED_PROTOCOL_HEADERS ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.h)
    list(APPEND GENERATED_PROTOCOL_SOURCES ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.c)
    list(APPEND GENERATED_PROTOCOL_SOURCES ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.c)
endif()

# Make protocol headers available as a custom target
set(GENERATED_PROTOCOL_ALL ${GENERATED_PROTOCOL_HEADERS} ${GENERATED_PROTOCOL_SOURCES})
if(GENERATED_PROTOCOL_ALL)
    add_custom_target(generate-protocol-headers DEPENDS ${GENERATED_PROTOCOL_ALL})
endif()

# Common log level definition
add_library(duc-core STATIC
    duc-log.c
)
target_include_directories(duc-core PUBLIC ${CMAKE_SOURCE_DIR}/include)

add_library(duc-ipc-client STATIC
    duc-ipc-client.c
)
target_include_directories(duc-ipc-client PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_compile_options(duc-ipc-client PUBLIC ${GLIB_CFLAGS} ${JSON_GLIB_CFLAGS})
target_link_libraries(duc-ipc-client PUBLIC ${GLIB_LIBRARIES} ${JSON_GLIB_LIBRARIES} duc-core)

add_subdirectory(compositor)
add_subdirectory(daemon)
add_subdirectory(shell)
add_subdirectory(settings)
add_subdirectory(files)
add_subdirectory(installer)
add_subdirectory(terminal)

if(WEBKIT_FOUND)
    add_subdirectory(mod-engine)
endif()
