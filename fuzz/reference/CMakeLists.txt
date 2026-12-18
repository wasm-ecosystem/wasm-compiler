project(vb_fuzz)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/FuzzDependencies.cmake")

add_executable(${PROJECT_NAME} EXCLUDE_FROM_ALL main.cpp FuzzTools.cpp)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_20)

target_link_libraries(${PROJECT_NAME}
	vb_libWasmModule
	Binaryen::Binaryen
	wabt::wabt
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "QCC")
	target_link_libraries(${PROJECT_NAME} c++fs)
endif()

EnableClangTidyMSVS(${PROJECT_NAME})
