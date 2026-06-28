set(DUC_PANEL_SOURCES
    main.c
    panel-window.c
    app-menu.c
    status-area.c
    clock-widget.c
    control-center.c
    workspace-indicator.c
)

add_executable(duc-panel ${DUC_PANEL_SOURCES} ${GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-client-protocol.c)
target_include_directories(duc-panel PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${GENERATED_PROTOCOL_DIR}
)
target_link_libraries(duc-panel PRIVATE
    duc-core
    ${GTK4_LIBRARIES}
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    ${WAYLAND_CLIENT_LIBRARIES}
    m
    rt
)
target_compile_options(duc-panel PRIVATE ${GTK4_CFLAGS} ${WAYLAND_CLIENT_CFLAGS})
