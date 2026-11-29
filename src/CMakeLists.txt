add_subdirectory(common)
add_subdirectory(engine)
add_subdirectory(preview)

if(BGENGINE_HOST)
    add_subdirectory(host)
endif()
