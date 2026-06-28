set(DUC_COMPOSITOR_SOURCES
    main.c
    server.c
    output.c
    input.c
    seat.c
    workspace.c
    shell.c
    xdg_shell.c
    xwayland.c
    render.c
    ipc.c
    config.c
    idle.c
)

add_executable(duc-compositor ${DUC_COMPOSITOR_SOURCES} ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.c)
add_dependencies(duc-compositor generate-protocol-headers)
target_include_directories(duc-compositor PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GENERATED_PROTOCOL_DIR}
)
target_compile_definitions(duc-compositor PRIVATE WLR_USE_UNSTABLE)
target_link_libraries(duc-compositor PRIVATE
    duc-core
    ${WLROOTS_LIBRARIES}
    ${WAYLAND_SERVER_LIBRARIES}
    ${GLIB_LIBRARIES}
    xkbcommon
    m
    rt
)
target_compile_options(duc-compositor PRIVATE
    ${WLROOTS_CFLAGS} ${WAYLAND_SERVER_CFLAGS} ${GLIB_CFLAGS})
