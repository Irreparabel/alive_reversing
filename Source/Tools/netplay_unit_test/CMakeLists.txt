set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# COOP: engine-freies Testziel. Die geprueften Einheiten sind header-only,
# daher kein Link gegen AliveLibAO/AliveLibAE/AliveLibCommon.
add_executable(netplay_unit_test netplay_unit_test.cpp)
add_test(netplay_unit_test netplay_unit_test)

if (MSVC)
    target_compile_options(netplay_unit_test PRIVATE /W4 /wd4996 /WX /MP)
endif()

target_include_directories(netplay_unit_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../AliveLibCommon)
target_compile_definitions(netplay_unit_test PRIVATE "_CRT_SECURE_NO_WARNINGS")

if (NOT MSVC)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    target_link_libraries(netplay_unit_test googletest project_warnings Threads::Threads)
else()
    target_link_libraries(netplay_unit_test googletest project_warnings)
endif()

set_property(TARGET netplay_unit_test PROPERTY FOLDER "Netplay")
