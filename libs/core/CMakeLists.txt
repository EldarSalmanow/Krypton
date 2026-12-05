add_library(krypton_core STATIC
        src/core/cipher_mode.cpp
        src/core/feistel_network.cpp
        src/core/hash.cpp
        src/core/mac_guffin_algorithm.cpp
        src/core/padding_mode.cpp
        src/core/rc6_algorithm.cpp
        src/core/utils.cpp
)

target_include_directories(krypton_core PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(krypton_core PUBLIC
        Boost::boost
)

add_library(Krypton::Core ALIAS krypton_core)
