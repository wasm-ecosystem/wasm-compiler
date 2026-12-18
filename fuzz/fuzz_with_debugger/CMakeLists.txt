project(vb_debugger_fuzz)
add_executable(${PROJECT_NAME} fuzz_with_debugger.cpp)

target_link_libraries(${PROJECT_NAME}
    vb_libWasmModule
)

if(DEFINED Linker_Files)
    AddLinkDependencies(${PROJECT_NAME} Linker_Files)
endif()

target_link_libraries(${PROJECT_NAME}
    vb_libutils
)

if(CXX_TARGET STREQUAL "tricore" AND
   CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Keep only the debugger-visible names in the Release ELF symbol table.
    set(gdbFuzzSymbols "${CMAKE_CURRENT_SOURCE_DIR}/gdb_fuzz_symbols.txt")
    set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY
        LINK_DEPENDS "${gdbFuzzSymbols}"
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        "-Wl,--retain-symbols-file=${gdbFuzzSymbols}"
    )
endif()

EnableClangTidyMSVS(${PROJECT_NAME})

add_subdirectory(tricore_fuzz_reproduce)

