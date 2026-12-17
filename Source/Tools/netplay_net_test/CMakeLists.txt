set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# COOP: engine-freies Testziel fuer den Netzwerkteil. Baut in beiden
# NETPLAY_COOP-Konfigurationen, kein Link gegen AliveLibAO/AE/Common.
add_executable(netplay_net_test netplay_net_test.cpp)
add_test(netplay_net_test netplay_net_test)

if (MSVC)
    target_compile_options(netplay_net_test PRIVATE /W4 /wd4996 /WX /MP)
endif()

target_compile_definitions(netplay_net_test PRIVATE "_CRT_SECURE_NO_WARNINGS")

if (NOT MSVC)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    target_link_libraries(netplay_net_test netplay_net enet googletest project_warnings Threads::Threads)
else()
    target_link_libraries(netplay_net_test netplay_net enet googletest project_warnings)
endif()

set_property(TARGET netplay_net_test PROPERTY FOLDER "Netplay")
