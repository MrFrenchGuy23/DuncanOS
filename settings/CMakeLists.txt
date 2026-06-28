set(DUC_SETTINGS_SOURCES
    main.c
    settings-window.c
    settings-categories.c
    settings-pane-generic.c
    settings-pane-appearance.c
    settings-pane-display.c
    settings-pane-keyboard.c
    settings-pane-network.c
    settings-pane-privacy.c
    settings-pane-sound.c
    settings-pane-accessibility.c
    settings-search.c
    settings-live-preview.c
)

set(DUC_SETTINGS_HEADERS
    settings-window.h
    settings-categories.h
    settings-search.h
    settings-pane-generic.h
    settings-pane-appearance.h
    settings-pane-display.h
    settings-pane-keyboard.h
    settings-pane-network.h
    settings-pane-privacy.h
    settings-pane-sound.h
    settings-pane-accessibility.h
    settings-live-preview.h
)

add_executable(duc-settings ${DUC_SETTINGS_SOURCES} ${DUC_SETTINGS_HEADERS})
target_include_directories(duc-settings PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-settings PRIVATE
    duc-core
    ${GTK4_LIBRARIES}
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    m
    rt
)
target_compile_options(duc-settings PRIVATE ${GTK4_CFLAGS})
