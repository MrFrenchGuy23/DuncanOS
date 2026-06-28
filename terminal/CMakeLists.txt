set(DUC_TERMINAL_SOURCES
    main.c
    terminal-window.c
    terminal-page.c
)

add_executable(duc-terminal ${DUC_TERMINAL_SOURCES})
target_include_directories(duc-terminal PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-terminal PRIVATE
    duc-core
    ${GTK4_LIBRARIES}
    ${GLIB_LIBRARIES}
    ${VTE_LIBRARIES}
    m
    rt
)
target_compile_options(duc-terminal PRIVATE ${GTK4_CFLAGS} ${VTE_CFLAGS})
