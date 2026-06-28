set(DUC_INSTALL_SOURCES
    main.c
    install-flow.c
    flatpak-backend.c
    permission-review.c
    progress-reporter.c
)

add_executable(duc-install ${DUC_INSTALL_SOURCES})
target_include_directories(duc-install PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(duc-install PRIVATE
    duc-core
    ${GLIB_LIBRARIES}
    ${JSON_GLIB_LIBRARIES}
    m
    rt
)
target_compile_options(duc-install PRIVATE ${GLIB_CFLAGS} ${JSON_GLIB_CFLAGS})
