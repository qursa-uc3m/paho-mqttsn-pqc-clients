cmake_minimum_required(VERSION 3.18)
project(paho_mqttsn_clients VERSION 0.1.0 LANGUAGES C CXX)

set(PAHO_SOURCE_DIR "" CACHE PATH "Local checkout of Eclipse Paho MQTT-SN")
set(WOLFSSL_CONTEXT_SOURCE "" CACHE FILEPATH "Optional mqttsn_configure_wolfssl implementation")
find_path(WOLFSSL_INCLUDE_DIR wolfssl/options.h REQUIRED)
find_library(WOLFSSL_LIBRARY wolfssl REQUIRED)

if(NOT PAHO_SOURCE_DIR)
    include(FetchContent)
    FetchContent_Declare(paho
        GIT_REPOSITORY https://github.com/eclipse-paho/paho.mqtt-sn.embedded-c.git
        GIT_TAG 4c9da82f6d5ae3abf55777d0fcc432aff1018217
        SOURCE_SUBDIR MQTTSNPacket/src)
    FetchContent_MakeAvailable(paho)
    set(PAHO_SOURCE_DIR "${paho_SOURCE_DIR}")
else()
    add_subdirectory("${PAHO_SOURCE_DIR}/MQTTSNPacket/src" packet)
endif()

add_library(session STATIC src/session.cpp src/transport.cpp)
target_compile_features(session PUBLIC cxx_std_17)
target_compile_options(session PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(session SYSTEM PRIVATE "${PAHO_SOURCE_DIR}/MQTTSNPacket/src" "${WOLFSSL_INCLUDE_DIR}")
target_link_libraries(session PRIVATE MQTTSNPacket "${WOLFSSL_LIBRARY}")
if(WOLFSSL_CONTEXT_SOURCE)
    target_sources(session PRIVATE "${WOLFSSL_CONTEXT_SOURCE}")
    target_compile_definitions(session PRIVATE CUSTOM_WOLFSSL_CONTEXT)
    target_link_libraries(session PRIVATE ${CMAKE_DL_LIBS})
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
foreach(role pub sub)
    add_executable(sn-${role} src/main.cpp)
    target_link_libraries(sn-${role} PRIVATE session)
    target_compile_options(sn-${role} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()
target_compile_definitions(sn-pub PRIVATE PUBLISHER)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME wire COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/wire.py"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    set_tests_properties(wire PROPERTIES TIMEOUT 30)
endif()
