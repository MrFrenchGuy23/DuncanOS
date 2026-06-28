set(DUC_DAEMON_SOURCES
    main.c
    ipc-listener.c
    settings-backend.c
    app-tracker.c
    updates.c
    power.c
    network.c
    audio.c
    notifications.c
    trash.c
    battery.c
)

add_executable(duc-daemon ${DUC_DAEMON_SOURCES})
target_include_directories(duc-daemon PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-daemon PRIVATE
    duc-core
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    ${PIPEWIRE_LIBRARIES}
    ${UDISKS_LIBRARIES}
    m
    rt
)
target_compile_options(duc-daemon PRIVATE ${GLIB_CFLAGS} ${JSON_GLIB_CFLAGS} ${PIPEWIRE_CFLAGS})
if(UDISKS_FOUND)
    target_compile_options(duc-daemon PRIVATE ${UDISKS_CFLAGS})
endif()
