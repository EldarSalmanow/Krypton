if(NOT gRPC_CPP_PLUGIN_EXECUTABLE AND TARGET gRPC::grpc_cpp_plugin)
    set(gRPC_CPP_PLUGIN_EXECUTABLE "$<TARGET_FILE:gRPC::grpc_cpp_plugin>")
endif()

if(NOT PROTOC_EXECUTABLE AND TARGET protobuf::protoc)
    set(PROTOC_EXECUTABLE "$<TARGET_FILE:protobuf::protoc>")
endif()

find_program(gRPC_CPP_PLUGIN_EXECUTABLE grpc_cpp_plugin REQUIRED)
find_program(PROTOC_EXECUTABLE protoc REQUIRED)

set(GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GENERATED_DIR}")

foreach(NAME auth chat contact notification transfer)
    list(APPEND PROTO_FILES "${CMAKE_CURRENT_SOURCE_DIR}/proto/${NAME}.proto")
    list(APPEND PROTO_OUTPUTS
            "${GENERATED_DIR}/${NAME}.pb.cc"
            "${GENERATED_DIR}/${NAME}.pb.h"
            "${GENERATED_DIR}/${NAME}.grpc.pb.cc"
            "${GENERATED_DIR}/${NAME}.grpc.pb.h"
    )
endforeach()

add_custom_command(
        OUTPUT ${PROTO_OUTPUTS}
        COMMAND "${PROTOC_EXECUTABLE}"
        --grpc_out=${GENERATED_DIR}
        --cpp_out=${GENERATED_DIR}
        --plugin=protoc-gen-grpc=${gRPC_CPP_PLUGIN_EXECUTABLE}
        -I "${CMAKE_CURRENT_SOURCE_DIR}/proto"
        "-I$<JOIN:$<TARGET_PROPERTY:protobuf::libprotobuf,INTERFACE_INCLUDE_DIRECTORIES>,;-I>"
        ${PROTO_FILES}
        DEPENDS ${PROTO_FILES}
        COMMAND_EXPAND_LISTS
        VERBATIM
)

add_library(krypton_api STATIC
        src/cipher.cpp
        src/protocol.cpp
        src/validation.cpp
        src/transfer.cpp

        ${PROTO_OUTPUTS}
)

target_link_libraries(krypton_api PUBLIC
        gRPC::grpc++
        protobuf::libprotobuf
)

target_include_directories(krypton_api PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${GENERATED_DIR}>
)

add_library(Krypton::API ALIAS krypton_api)
