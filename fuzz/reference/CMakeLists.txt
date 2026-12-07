project(vb_fuzz)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
find_package(Binaryen REQUIRED)
find_package(wabt 1.0.42 EXACT CONFIG REQUIRED)

add_executable(${PROJECT_NAME} EXCLUDE_FROM_ALL main.cpp FuzzTools.cpp)

target_link_libraries(${PROJECT_NAME}
	vb_libWasmModule
	Binaryen::Binaryen
	wabt::wabt
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "QCC")
	target_link_libraries(${PROJECT_NAME} c++fs)
endif()

EnableClangTidyMSVS(${PROJECT_NAME})
