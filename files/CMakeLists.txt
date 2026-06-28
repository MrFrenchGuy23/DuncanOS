set(DUC_FILES_SOURCES
    main.c
    file-window.c
    file-sidebar.c
    file-view-icons.c
    file-view-list.c
    file-view-columns.c
    file-view-gallery.c
    file-model.c
    file-tags.c
    file-search.c
    file-quick-look.c
    file-operations.c
    file-properties.c
    path-bar.c
)

add_executable(duc-files ${DUC_FILES_SOURCES})
target_include_directories(duc-files PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-files PRIVATE
    duc-core
    ${GTK4_LIBRARIES}
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    m
    rt
)
target_compile_options(duc-files PRIVATE ${GTK4_CFLAGS} ${JSON_GLIB_CFLAGS})
