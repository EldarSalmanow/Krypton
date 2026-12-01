# Путь: /tests/CMakeLists.txt

add_executable(krypton_tests
        libs/core/mac_guffin_algorithm_test.cpp
        libs/core/rc6_algorithm_test.cpp
)

target_link_libraries(krypton_tests PRIVATE
        Krypton::Core
        GTest::gtest_main
)

# Интеграция с CTest
include(GoogleTest)
gtest_discover_tests(krypton_tests)