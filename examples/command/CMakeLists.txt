if (WHISPER_SDL2)
    set(TARGET whisper-command)
    add_executable(${TARGET} command.cpp)

    include(DefaultTargetOptions)

    target_link_libraries(${TARGET} PRIVATE common common-sdl whisper ${CMAKE_THREAD_LIBS_INIT})

    install(TARGETS ${TARGET} RUNTIME)
endif ()

# WebSocket server for command publishing
if (WHISPER_SDL2)
    set(TARGET command-ws-server)
    add_executable(${TARGET} command-ws-server.cpp)

    include(DefaultTargetOptions)

    target_include_directories(${TARGET} PRIVATE 
        ${websocketpp_SOURCE_DIR}
        ${asio_SOURCE_DIR}/asio/include
    )

    target_compile_definitions(${TARGET} PRIVATE ASIO_STANDALONE)

    target_link_libraries(${TARGET} PRIVATE ${CMAKE_THREAD_LIBS_INIT})

    install(TARGETS ${TARGET} RUNTIME)
endif ()
