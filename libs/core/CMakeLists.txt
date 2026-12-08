add_library(krypton_core STATIC
        src/asymmetric/diffie_hellman.cpp

        src/base/random.cpp

        src/digest/hash.cpp
        src/digest/key_derivation.cpp

        src/math/number_theory.cpp
        src/math/primality_test.cpp
        src/math/primitive_root.cpp

        src/protocols/payload_codec.cpp

        src/symmetric/algorithms/mac_guffin_algorithm.cpp
        src/symmetric/algorithms/rc6_algorithm.cpp
        src/symmetric/modes/cipher_mode.cpp
        src/symmetric/modes/padding_mode.cpp
        src/symmetric/cipher_context.cpp
        src/symmetric/cipher_factory.cpp
)

target_include_directories(krypton_core
        PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        PRIVATE src/private
)

target_link_libraries(krypton_core
        PUBLIC Boost::headers
        PRIVATE libsodium::libsodium
)

add_library(Krypton::Core ALIAS krypton_core)
