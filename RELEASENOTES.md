# Wasm Compiler Release Notes

## 6.0.0(Unreleased)

### Bug fix

- fix memory.grow may stack overflow in native helper in passive protection mode
- Exclude the passive interruption page from module RAM usage

## 5.0.0

### Bug fix

- Fix x86-64 and AArch64 tracePoint register saves overwriting live stack return values
- Fix TriCore stack copies writing to the wrong slot when source and destination offsets are large
- Fix if statements with return values but no else skipping local write-back on the true path
- Fix AArch64 V1 imports overwriting native arguments when register moves reuse overlapping Wasm scratch registers
- Only load return value on demand and avoid spill in load return value
- Fix runtime initialization failure handling and cleanup:
  - Prevent stacktrace printing from accessing uninitialized module metadata
  - Report initialization failures as `RuntimeError`
  - Reset released virtual-memory mappings to prevent repeated un-mapping during retries or destruction

## 5.0.0-rc3

### Performance improvements

- Shrink passive interruption checkpoints overhead with a dedicated guard page

### Bug fix

- Fix x86-64 division and remainder special-case paths skipping divisor-induced register spills
- Fix live-value corruption when spilling registers before overwriting a TriCore register pair
- Fix TriCore aligned 4-byte and 8-byte linked-memory builtin loads skipping register spills
- Fix temporary stack slot allocation during tail-call argument preparation
- Fix stack spill handling during call argument preparation
- Fix unsafe memory target-hint reuse in AArch64 `i64.extend_i32_u` that causes incorrect zero-extension
- Fix AArch64 `memory.grow` failure paths skipping register spills
- Fix TriCore `memory.grow` accepting unsigned size overflow and shrinking memory

## 5.0.0-rc2

### Feature

- Add `STACK_HEAD_ROOM` (default: 1024 bytes) for active stack overflow protection, replacing `STACKSIZE_LEFT_BEFORE_NATIVE_CALL`.
  `Runtime::setStackFence()` now takes the hard lower stack limit; the Wasm stack boundary is this limit plus the headroom, rounded up to ABI alignment.

### Performance improvements

- Optimized `memory.copy` with smaller code size

### Bug fix

- Fix getContextPC is not enabled when passive stack overflow protection only
- Fix memory allocation failure handling and runtime initialization exception safety
- Fix x86_64 tail-call argument corruption when swapping mixed 32-bit and 64-bit values
- Fix incorrect zero-extension of memory-backed i32 values in x86_64 `i64.extend_i32_u`
- Fix cmake shared library build failed by removing cmake target vb_extensions to resolve cyclic dependencies

## 5.0.0-rc1

### Feature

- Support customer wasm module identifier. Also used for tracing identifier

### Performance improvements

- Reuse repeated stack-based call parameters after loading the value into a register, reducing redundant loads
- x86_64 backend:
  avoid unnecessary stack push and pop during builtin.tracePoint

### Bug fix

- Fix setTraceBuffer may delay taking effect
- Fix requestInterruption may delay taking effect
- Fix builtin.tracePoint didn't check stack fence on active protection mode
- Fix timestamp corruption of first trace item in AArch64 tracing backend

## 5.0.0-rc0

### Feature

- Support `return_call` instruction
- Support `return_call_indirect` instruction
- Performance improvement: defer emitting some move in `condenseParameter` to reduce spills

## Release v4 known issues

- Fix runtime initialization failure handling and cleanup
- Fix x86-64 and AArch64 tracePoint register saves overwriting live stack return values
- TriCore stack copies writing to the wrong slot when source and destination offsets are large
- Fix if statements with return values but no else skipping local write-back on the true path
- loop parameter overwritten when br_if is not taken
- br_table return dirty value when scratch reg holds the return value

## 4.2.0

- Fix BAZEL integration dependency issue

## 4.1.2

- x86_64 backend:
  - Fix i32.div compile crash when arg1 is 64 bit memory storage

## 4.1.1

- x86_64 backend:
  - Fix windows x86_64 native ABI didn't save 128bit xmm registers correctly
  - Fix Native to Wasm Function entry compared stack pointer by wrong size

## 4.1.0

### Feature

- Performance improvements:
  - resolve constant `br_if` conditions at compile time to avoid emitting unnecessary branch handling
- Dump mutable i32 globals in 'dumpMemoryRegion'

## 4.0.1

### Bug Fixes

- increased robustness of WasmModule::setupRuntime to avoid null pointer

## 4.0.0

### Feature

- Fix SPDX format

- Support multi return values import function
- Support immutable import globals
- Support default import API 'dumpMemoryRegion'
- Performance improvements:
  - 2% code size reduce on tricore
  - 2% cpu performance improvement on polybench
  - faster function call by less reg spills and moves than v3

### Bug Fixes

- Fixed the problem that load opcode will trigger Implement Limitation on TRICORE.
- Fixed the misbehavior of wasm memcpy on x86 backend
- Fix SPDX format
- Fix encoding compatibility
- Fixed wrong machine type for type_cast instruction
- Fix missed signatureType in findGlobalByName
- x86_64 backend:
  - fix wrong register selection of f32/f64 max/min.
- Tricore backend:
  - fixed i32.load16_s and i32.load16_u producing incorrect results with unaligned addresses due to shared load cache between signed and unsigned variants

### Internal changes

- Condense order changed to top->end

## Release v3 known issues

- Fix runtime initialization failure handling and cleanup (stacktrace and virtual-memory mapping cleanup only in v3; fixed in 5.0.0):
- Fix x86-64 and AArch64 tracePoint register saves overwriting live stack return values (AArch64 only in v3; fixed in 5.0.0)
- TriCore stack copies writing to the wrong slot when source and destination offsets are large (fixed in 5.0.0)
- Fix if statements with return values but no else skipping local write-back on the true path (fixed in 5.0.0)
- [Bug fixed by 5.0.0](#5.0.0)
- [Bug fixed by 5.0.0-rc2](#5.0.0-rc2)
- [Bug fixed by 4.1.2](#412)
- [Bug fixed by 4.1.1](#411)

## 3.0.3

Add u32 and u64 type to WasmValue

## 3.0.2

### Feature

- Add version number to checking to binary module

### Bug Fixes

- Fixed the issue where each memory access on TRICORE would call the memory extend function.
- Fixed the issue where `setMaxRam` will crash when wasm module does not initialize runtime.

## 3.0.1

### Bug Fixes

- Fixed `memory.grow` will provide wrong page size to runtime.

## 3.0.0

### Feature

- Implemented multi values feature.
- Refine signal handler for better working with system coredump. (cherry-pick from 2.3.4)
- Add a WasmModule class wrappers over raw compiler and runtime. It saves integrator from handling low level interfaces.
- Add experimental support for DWARF5 debugging symbols.
- API `abortTrap` is removed.
- Import functions must assign last parameter as a `T*` context.
- Add `builtin.tracePoint` API for tracing without performance overhead.
  - Tracing Extension is designed for record this trace points and write to file.

### Bug Fixes

- Fixed `builtin.isFunctionLinked` return incorrect result when index larger than 256. (cherry-pick from 2.3.5)
- Fixed that `recoverGlobalsToRegs` will dirty write `addrParamRegs[3]` in exported function wrapper (with multi values).
- Fixed emitted instructions for select, keep CPUFlags unchanged.
- Fixed API function can't interrupt a Module when the API is call indirectly

### Breaking Changes

- Unify exported ModuleFunction, RawModuleFunction API.
- Trap code is cleaned at exit of Wasm function call
- Add check of mmap failed in MemUtils
- Added compilerMemoryAllocFnc and compilerMemoryFreeFnc used for compiler-time-stack memory management in Compiler construction, and allow user-defined context (like maxRAM).

#### Tricore backend

- Stop supporting of tc1.6 and only support tc1.8

## Release v2 known issues

- Fix runtime initialization failure handling and cleanup (stacktrace and virtual-memory mapping cleanup only in v2; fixed in 5.0.0):
- TriCore stack copies writing to the wrong slot when source and destination offsets are large (fixed in 5.0.0)
- [Bug fixed by 5.0.0](#5.0.0)
- [Bug fixed by 5.0.0-rc2](#5.0.0-rc2)
- [Bug fixed by 5.0.0-rc1](#5.0.0-rc1)
- [Bug fixed by 4.1.1](#411)
- [Bug fixed by 3.0.10](#3010)
- [Bug fixed by 3.0.9](#309)
- [Bug fixed by 3.0.4](#304)

## 2.2.3

- Replace `vb_MemUtils` with `vb_libutils` for tricore backend.

### Bug Fixes

- Fixed incorrect parameter alignment in runtime.
- TriCore Backend:
  Fix f32NanToCanonical assert failure

## 2.2.2

- Use LINEAR_MEMORY_BOUNDS_CHECKS on real time operation system e.g. QNX by default.
- `builtin.isFunctionLinked` takes table index as parameter instead of function index. This change is for consistency with frontend compiler.

### Bug fixes

- Fix mis use of fucIndex and sigIndex in tricore emitWasmToNativeAdapter, which may lead to crash.

## 2.2.1

### Bug Fixes

- Fixed compile errors in `Exception::what` introduced by `VB_DISABLE_NOEXCEPT`.

## 2.2.0

### Feature

- Streamlined stacktrace implementation.
- Implemented sign extension instructions.
- Implemented bulk memory `memory.copy` and `memory.fill` instructions.
- Added support for debugging Wasm modules.
- Added new builtin function: `copyFromLinkedMemory`.
- add persistent mode of signal handler

### Improvement

- During call import function, only save volatile registers and native ABI parameter registers
- Added compilation option `VB_DISABLE_NOEXCEPT` to disable `noexcept`.
- Optimized emitted jit code for `drop` opcode.
- Changed WasmABI, store and recover in reg local on demand (#118).
- Introduced control flow analysis to reduce check stack fences in active stack overflow check mode.
- Allocated register for the first i32 global.
- Optimized emitted jit code for `br_table` opcode.
- Refactor compile flow of select instruction
- TriCore Backend
  - Optimized emitted jit code for `ctz` opcode.
  - Optimized memory bound check with `FCALL` and `FRET` instructions.
  - Optimized with 16bit instructions for mov/add/ldr/str/eq/lt.
  - Improved performance of 64-bit add/sub/and/or/xor.
  - Improved performance of compare with imm.
  - Supported odd length of linked memory.

### Breaking Changes

- Replaced "eager" parameter of LinearMemoryAllocator with a compile-time config EAGER_ALLOCATION so compiler can take advantage of this setting.

- ILogger receives `Span<char const> const &` as parameter.

### Bug fixes

- Fixed a bug where block-expr following an always-negated if-expr would emit incorrect jit code.
- Fixed a bug where target result types mismatched `br_table` in unreachable block would fail module validation.
- Fixed a bug where high register pressure will crash the compiler.
- TriCore Backend
  - Fixed a bug where parameters reg will be overwritten.
  - Fixed a bug where `load` will overwrite other scratch registers.

## 2.1.3

- Compiler can now take an rvalue reference of the output binary directly.

## 2.1.2

- Fixed incorrect trap error messages.

## 2.1.1

- Fixed a bug where compilation could fail with unknown/missing imports.

## 2.1.0

- Added an option to allow compilation with unknown/missing imports. Calling such a function will produce a trap with TrapCode::CALLED_FUNCTION_NOT_LINKED
- Added a new builtin function isFunctionLinked which takes a function index as parameter and returns 1 if this function is linked (or defined in the Wasm module, i.e. can be called) and 0 otherwise
- Removed config option USE_MOCK_IMPORTS
- Added an optimization so if(-else) statements for which the condition can be evaluated at compile-time only produce one of the two blocks and no branch
- Removed auto-unlink feature and the corresponding entry in config.hpp
- Optimized trap handling and reordered TrapCode enum entries

## 2.0.5

- Linked memory is now auto-unlinked by default when a new API call is performed. This can be configured in config.hpp.
- Improvements for TriCore
  - Remove unneeded destructor, static variables and do not rely on global variables being initialized
  - TriCore will now default to statically linked AUX functions
