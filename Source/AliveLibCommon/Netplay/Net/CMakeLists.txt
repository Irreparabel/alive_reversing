set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# COOP: Transport des Netzwerk-Coops (ENet plus eigener Netzwerk-Thread).
# Engine-frei; baut in beiden NETPLAY_COOP-Konfigurationen.
add_library(netplay_net STATIC
    NetSession.cpp
    NetSession.hpp
    SessionAuth.cpp
    SessionAuth.hpp
    Sha256Portable.hpp
    )

target_include_directories(netplay_net PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../..)

if (MSVC)
    target_compile_options(netplay_net PRIVATE /W4 /WX /MP)
endif()

if (NOT MSVC)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    target_link_libraries(netplay_net PUBLIC enet Threads::Threads PRIVATE project_warnings)
else()
    target_link_libraries(netplay_net PUBLIC enet PRIVATE project_warnings)
endif()

# Sitzungscode: Zufall und HMAC-SHA256 kommen auf Windows aus BCrypt.
if (WIN32)
    target_link_libraries(netplay_net PRIVATE bcrypt)
endif()

# AliveLibAO linkt netplay_net im ON-Build und wird selbst exportiert.
export(TARGETS netplay_net FILE netplay_net.cmake)
set_property(TARGET netplay_net PROPERTY FOLDER "Netplay")
