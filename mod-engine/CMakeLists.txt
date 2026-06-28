set(DUC_MOD_SOURCES
    main.c
    mod-manager.c
    widget-runtime.c
    shell-mod-hooks.c
    mod-marketplace.c
    theme-engine.c
)

add_executable(duc-mod-engine ${DUC_MOD_SOURCES})
target_include_directories(duc-mod-engine PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-mod-engine PRIVATE
    duc-core
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    ${WEBKIT_LIBRARIES}
    m
    rt
)
target_compile_options(duc-mod-engine PRIVATE ${WEBKIT_CFLAGS} ${JSON_GLIB_CFLAGS})
