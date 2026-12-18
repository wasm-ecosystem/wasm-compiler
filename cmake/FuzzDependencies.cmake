list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}")

find_package(Binaryen REQUIRED)

set(WABT_ROOT "" CACHE PATH "WABT build or install root for local fuzz builds")
if(WABT_ROOT)
	if(EXISTS "${WABT_ROOT}/libwabt.a")
		set(WABT_LIBRARY "${WABT_ROOT}/libwabt.a")
	elseif(EXISTS "${WABT_ROOT}/lib/libwabt.a")
		set(WABT_LIBRARY "${WABT_ROOT}/lib/libwabt.a")
	else()
		message(FATAL_ERROR "WABT static library not found under WABT_ROOT=${WABT_ROOT}")
	endif()
	set(WABT_INCLUDE_DIRS)
	foreach(wabt_include_dir "${WABT_ROOT}/include" "${WABT_ROOT}/../include")
		if(EXISTS "${wabt_include_dir}/wabt/config.h" OR EXISTS "${wabt_include_dir}/wabt/interp/interp.h")
			list(APPEND WABT_INCLUDE_DIRS "${wabt_include_dir}")
		endif()
	endforeach()
	if(NOT WABT_INCLUDE_DIRS)
		message(FATAL_ERROR "WABT headers not found under WABT_ROOT=${WABT_ROOT}")
	endif()

	find_package(OpenSSL REQUIRED)
	add_library(wabt::wabt STATIC IMPORTED GLOBAL)
	set_target_properties(wabt::wabt PROPERTIES
		IMPORTED_LOCATION "${WABT_LIBRARY}"
		INTERFACE_INCLUDE_DIRECTORIES "${WABT_INCLUDE_DIRS}"
		INTERFACE_LINK_LIBRARIES OpenSSL::Crypto
	)
else()
	find_package(wabt 1.0.42 CONFIG REQUIRED)
endif()
