cmake_minimum_required(VERSION 3.21)
project(wuwe_runtime_consumer_fixture LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Concurrent)
find_package(wuwe 1.0 CONFIG REQUIRED)

add_executable(wuwe_runtime_consumer_fixture consumer_api_tests.cpp)
target_compile_features(wuwe_runtime_consumer_fixture PRIVATE cxx_std_20)
target_link_libraries(wuwe_runtime_consumer_fixture PRIVATE
    Qt6::Core
    Qt6::Concurrent
    wuwe::wuwe_runtime_core
)

if(MSVC)
    target_compile_options(wuwe_runtime_consumer_fixture PRIVATE /W4 /permissive- /utf-8)
endif()

enable_testing()
add_test(NAME wuwe_runtime_consumer_fixture COMMAND wuwe_runtime_consumer_fixture)
set_tests_properties(wuwe_runtime_consumer_fixture PROPERTIES
    TIMEOUT 30
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
