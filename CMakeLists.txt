cmake_minimum_required(VERSION 3.20)

# Standalone package setup ---------------------------------------------------

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(CartingProto VERSION 2.0.0 LANGUAGES C)
    include(CTest)
endif()

# Portable C99 protocol library ----------------------------------------------

add_library(carting_proto STATIC src/carting_proto.c src/carting_common.c src/carting_parameter.c src/carting_endpoint.c src/carting_motor.c)
add_library(CartingProto::CartingProto ALIAS carting_proto)
target_include_directories(carting_proto PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(carting_proto PUBLIC c_std_99)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(carting_proto PRIVATE -Wall -Wextra -Wconversion -Werror)
endif()

# Standalone and parent-project tests ----------------------------------------

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(carting_proto_test tests/test_carting_proto.c)
    target_link_libraries(carting_proto_test PRIVATE carting_proto)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(carting_proto_test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    elseif(MSVC)
        target_compile_options(carting_proto_test PRIVATE /UNDEBUG)
    endif()
    add_test(NAME carting_proto COMMAND carting_proto_test)
endif()
