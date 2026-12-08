add_executable(krypton_tests
        libs/api/cipher_transfer_test.cpp
        libs/core/cipher_context_test.cpp
        libs/core/hash_test.cpp
        libs/core/key_exchange_test.cpp
        libs/core/mac_guffin_algorithm_test.cpp
        libs/core/payload_codec_test.cpp
        libs/core/rc6_algorithm_test.cpp
)

target_link_libraries(krypton_tests PRIVATE
        Krypton::API
        Krypton::Core

        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(krypton_tests)
