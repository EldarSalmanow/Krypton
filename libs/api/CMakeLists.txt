find_program(gRPC_CPP_PLUGIN_EXECUTABLE grpc_cpp_plugin)
find_program(PROTOC_EXECUTABLE protoc)

set(PROTO_FILES
        proto/auth.proto
        proto/chat.proto
        proto/contacts.proto
)

set(PROTO_SOURCES "")
set(PROTO_HEADERS "")

foreach(FILE_ ${PROTO_FILES})
    get_filename_component(FILE_WE ${FILE_} NAME_WE)

    set(GENERATED_SOURCE
            "${CMAKE_CURRENT_SOURCE_DIR}/generated/${FILE_WE}.pb.cc"
            "${CMAKE_CURRENT_SOURCE_DIR}/generated/${FILE_WE}.grpc.pb.cc"
    )
    set(GENERATED_HEADER
            "${CMAKE_CURRENT_SOURCE_DIR}/generated/${FILE_WE}.pb.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/generated/${FILE_WE}.grpc.pb.h"
    )

    list(APPEND PROTO_SOURCES ${GENERATED_SOURCE})
    list(APPEND PROTO_HEADERS ${GENERATED_HEADER})

    add_custom_command(
            OUTPUT ${GENERATED_SOURCE} ${GENERATED_HEADER}
            COMMAND ${PROTOC_EXECUTABLE}
            ARGS --grpc_out=${CMAKE_CURRENT_SOURCE_DIR}/generated
            --cpp_out=${CMAKE_CURRENT_SOURCE_DIR}/generated
            --plugin=protoc-gen-grpc=${gRPC_CPP_PLUGIN_EXECUTABLE}
            -I ${CMAKE_CURRENT_SOURCE_DIR}/proto
            ${CMAKE_CURRENT_SOURCE_DIR}/${FILE_}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${FILE_}
    )
endforeach()

add_library(krypton_api STATIC
        ${PROTO_SOURCES}
        ${PROTO_HEADERS}
)

target_link_libraries(krypton_api PUBLIC
        gRPC::grpc++
        protobuf::libprotobuf
)

target_include_directories(krypton_api PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/generated>
)

add_library(Krypton::API ALIAS krypton_api)
