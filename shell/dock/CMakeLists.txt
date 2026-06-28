set(DUC_DOCK_SOURCES
    main.c
    dock-window.c
    dock-icon.c
    dock-app-list.c
    docklet-trash.c
    docklet-downloads.c
)

add_executable(duc-dock ${DUC_DOCK_SOURCES})
target_include_directories(duc-dock PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-dock PRIVATE
    duc-core
    ${GTK4_LIBRARIES}
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    m
    rt
)
target_compile_options(duc-dock PRIVATE ${GTK4_CFLAGS} ${JSON_GLIB_CFLAGS})
