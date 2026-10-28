# before abletonmove and push2, which use it
add_subdirectory(libusb EXCLUDE_FROM_ALL)
add_subdirectory(abletonmove EXCLUDE_FROM_ALL)
add_subdirectory(eurorack EXCLUDE_FROM_ALL)
add_subdirectory(exprtk EXCLUDE_FROM_ALL)
add_subdirectory(freeverb EXCLUDE_FROM_ALL)
if(NOT BESPOKE_SYSTEM_JSONCPP)
  add_subdirectory(json EXCLUDE_FROM_ALL)
  message(STATUS "Using bundled jsoncpp")
endif()
add_subdirectory(leathers EXCLUDE_FROM_ALL)
add_subdirectory(nanovg EXCLUDE_FROM_ALL)
add_subdirectory(oddsound-mts EXCLUDE_FROM_ALL)
add_subdirectory(psmove EXCLUDE_FROM_ALL)
add_subdirectory(push2 EXCLUDE_FROM_ALL)
if(NOT BESPOKE_SYSTEM_READERWRITERQUEUE)
  add_subdirectory(readerwriterqueue EXCLUDE_FROM_ALL)
  message(STATUS "Using bundled readerwriterqueue")
endif()
add_subdirectory(scalable-font2 EXCLUDE_FROM_ALL)

if(BESPOKE_ENABLE_PYTHON)
    set(PYBIND11_NOPYTHON TRUE)
    if(NOT BESPOKE_SYSTEM_PYBIND11)
      message(STATUS "Using bundled pybind11")
      add_subdirectory(pybind11 EXCLUDE_FROM_ALL)
    else()
      message(STATUS "Using system installed pybind11")
      include(FindPkgConfig)
      find_package(pybind11 COMPONENTS REQUIRED)
    endif()
    add_library(bespoke_pybind11_wrapper INTERFACE)
    target_compile_definitions(bespoke_pybind11_wrapper INTERFACE PYBIND11_EXPORT=)
    target_link_libraries(bespoke_pybind11_wrapper INTERFACE pybind11::pybind11)
    add_library(bespoke::pybind11 ALIAS bespoke_pybind11_wrapper)
endif()

if(NOT BESPOKE_SYSTEM_TUNING_LIBRARY)
  add_subdirectory(tuning-library EXCLUDE_FROM_ALL)
  message(STATUS "Using bundled tuning-library")
else()
  find_file(TUNING_LIB_TUNINGS NAMES Tunings.h PATHS /usr/local/include /usr/include REQUIRED)
  find_file(TUNING_LIB_TUNINGS_IMPL NAMES TuningsImpl.h PATHS /usr/local/include /usr/include REQUIRED)
  message(STATUS "Using system provided tuning-library")
endif()
add_subdirectory(xwax EXCLUDE_FROM_ALL)

if (NOT BESPOKE_USE_SYSTEM_FAUST)
  message(STATUS "Using bundled libfaust")
    set(INCLUDE_STATIC     ON CACHE BOOL "" FORCE)
    set(INCLUDE_EXECUTABLE OFF)
    set(INCLUDE_OSC        OFF)
    set(INCLUDE_HTTP       OFF)
    set(INCLUDE_EMCC       OFF)
    set(INCLUDE_WASM_GLUE  OFF)
  if(BESPOKE_FAUST_BACKEND STREQUAL "interpreter")
    message(STATUS "Faust interpreter backend enabled")
    include(${CMAKE_CURRENT_SOURCE_DIR}/faust/build/backends/interp.cmake)
    set(INCLUDE_LLVM      OFF CACHE BOOL   "" FORCE)
    set(LLVM_INCLUDE_DIRS ""  CACHE STRING "" FORCE)
  elseif(BESPOKE_FAUST_BACKEND STREQUAL "llvm" OR
         BESPOKE_FAUST_BACKEND STREQUAL "llvm_system" OR
         BESPOKE_FAUST_BACKEND STREQUAL "llvm_download")
    message(STATUS "Faust LLVM backend enabled (${BESPOKE_FAUST_BACKEND})")
    # Acquire LLVM: a system install only (llvm_system), a system install with
    # a download fallback (llvm), or a download only (llvm_download), then feed
    # its layout to the Faust build below.
    if(BESPOKE_FAUST_BACKEND STREQUAL "llvm_system")
      set(_llvm_mode "never")
    elseif(BESPOKE_FAUST_BACKEND STREQUAL "llvm")
      set(_llvm_mode "detect")
    else()
      set(_llvm_mode "always")
    endif()
    include(${CMAKE_SOURCE_DIR}/Source/cmake/obtain-llvm.cmake)
    bespoke_obtain_llvm("${_llvm_mode}")
    include(${CMAKE_SOURCE_DIR}/Source/cmake/llvm-backends.cmake)
    if(WIN32)
        # The base generator/instructions_compiler.cpp emits interpreter_dsp
        # references under MSVC (a faust MSVC-specific instantiation), but the
        # plain LLVM-backend build omits generator/interpreter/*.cpp, leaving
        # those symbols undefined at link time. Compile the interpreter backend
        # into the staticlib on Windows so they resolve; BespokeSynth never
        # invokes it at runtime in an LLVM build.
        set(INTERP_BACKEND STATIC CACHE STRING "Include Interpreter backend" FORCE)
    endif()
    set(INCLUDE_LLVM      ON  CACHE BOOL   "" FORCE)
    # Downloaded LLVM is linked as static archives; a system install may be
    # static or shared (llvm-config picks whichever it ships).
    if(BESPOKE_LLVM_LINK_SHARED STREQUAL "shared")
      set(LINK_LLVM_STATIC OFF CACHE BOOL "" FORCE)
    else()
      set(LINK_LLVM_STATIC ON  CACHE BOOL "" FORCE)
    endif()
    # Don't let Faust's post-build combine the LLVM archives into libfaust.a;
    # we link the LLVM libraries directly from BespokeSynth instead.
    set(INCLUDE_LLVM_STATIC_IN_ARCHIVE OFF CACHE BOOL "" FORCE)
    if(BESPOKE_LLVM_DOWNLOADED)
      message(STATUS "Using downloaded LLVM ${LLVM_PACKAGE_VERSION} at ${LLVM_DIR}")
    else()
      message(STATUS "Using system LLVM ${LLVM_PACKAGE_VERSION} at ${LLVM_DIR}")
    endif()
    message(STATUS "LLVM include dirs: ${LLVM_INCLUDE_DIRS}")
    message(STATUS "LLVM lib dir: ${LLVM_LIB_DIR}")
  else()
    message(FATAL_ERROR "BESPOKE_FAUST_BACKEND must be 'interpreter', 'llvm', 'llvm_system', or 'llvm_download', got '${BESPOKE_FAUST_BACKEND}'")
  endif()

  add_subdirectory(
    ${CMAKE_CURRENT_SOURCE_DIR}/faust/build
    ${CMAKE_BINARY_DIR}/faust
    )

else()
  message(STATUS "Using system-provided libfaust")
endif()