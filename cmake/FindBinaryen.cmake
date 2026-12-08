if(Binaryen_ROOT)
	unset(Binaryen_INCLUDE_DIR CACHE)
	unset(Binaryen_LIBRARY CACHE)
	find_path(Binaryen_INCLUDE_DIR NAMES binaryen-c.h PATHS "${Binaryen_ROOT}/include" NO_DEFAULT_PATH)
	find_library(Binaryen_LIBRARY NAMES binaryen PATHS
		"${Binaryen_ROOT}/lib"
		"${Binaryen_ROOT}/lib64"
		"${Binaryen_ROOT}/lib/${CMAKE_LIBRARY_ARCHITECTURE}"
		NO_DEFAULT_PATH
	)
else()
	string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" binaryen_processor)
	if(binaryen_processor MATCHES "aarch64|arm64")
		set(binaryen_arch aarch64)
	elseif(binaryen_processor MATCHES "x86_64|amd64")
		set(binaryen_arch x86_64)
	else()
		message(FATAL_ERROR "Unsupported architecture: ${CMAKE_SYSTEM_PROCESSOR}")
	endif()

	set(binaryen_release_tag version_134.a)
	include(FetchContent)
	if(POLICY CMP0135)
		cmake_policy(SET CMP0135 NEW)
	endif()
	FetchContent_Declare(binaryen_prebuilt
		URL "https://github.com/WebAssembly/binaryen/releases/download/${binaryen_release_tag}/binaryen-${binaryen_release_tag}-${binaryen_arch}-linux.tar.gz"
	)
	FetchContent_MakeAvailable(binaryen_prebuilt)

	set(Binaryen_INCLUDE_DIR "${binaryen_prebuilt_SOURCE_DIR}/include")
	set(Binaryen_LIBRARY "${binaryen_prebuilt_SOURCE_DIR}/lib/libbinaryen.a")
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Binaryen REQUIRED_VARS Binaryen_INCLUDE_DIR Binaryen_LIBRARY)

find_package(Threads REQUIRED)
add_library(Binaryen::Binaryen UNKNOWN IMPORTED)
set_target_properties(Binaryen::Binaryen PROPERTIES
	IMPORTED_LOCATION "${Binaryen_LIBRARY}"
	INTERFACE_INCLUDE_DIRECTORIES "${Binaryen_INCLUDE_DIR}"
	INTERFACE_LINK_LIBRARIES Threads::Threads
)
