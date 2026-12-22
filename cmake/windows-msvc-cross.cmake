# Cross-compile fable3.exe on Linux with clang/lld against an xwin splat of the
# MSVC CRT/STL and the Windows SDK. Pass -DXWIN_ROOT=<splat> (or set XWIN_ROOT).
if(NOT XWIN_ROOT AND DEFINED ENV{XWIN_ROOT})
  set(XWIN_ROOT "$ENV{XWIN_ROOT}")
endif()
if(XWIN_ROOT)
  set(XWIN_ROOT "${XWIN_ROOT}" CACHE PATH "xwin splat of the MSVC CRT and Windows SDK")
endif()
if(NOT XWIN_ROOT)
  message(FATAL_ERROR "XWIN_ROOT is not set. Point it at an xwin splat of the MSVC CRT and Windows SDK.")
endif()
if(NOT EXISTS "${XWIN_ROOT}/crt/include/vector" AND NOT EXISTS "${XWIN_ROOT}/crt/include/yvals.h")
  message(FATAL_ERROR "XWIN_ROOT=${XWIN_ROOT} does not look like an xwin splat (missing crt/include).")
endif()

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(NOT CMAKE_C_COMPILER)
  set(CMAKE_C_COMPILER clang)
endif()
if(NOT CMAKE_CXX_COMPILER)
  set(CMAKE_CXX_COMPILER clang++)
endif()
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_RC_COMPILER llvm-rc)
set(CMAKE_LINKER lld-link)
# llvm-ar keeps CMake's GNU archive rules (qc); llvm-lib rejects those flags.
set(CMAKE_AR llvm-ar)
set(CMAKE_RANLIB llvm-ranlib)

set(_xwin_includes
  "${XWIN_ROOT}/crt/include"
  "${XWIN_ROOT}/sdk/include/ucrt"
  "${XWIN_ROOT}/sdk/include/um"
  "${XWIN_ROOT}/sdk/include/shared"
  "${XWIN_ROOT}/sdk/include/winrt"
  "${XWIN_ROOT}/sdk/include/cppwinrt")
set(_xwin_libs
  "${XWIN_ROOT}/crt/lib/x86_64"
  "${XWIN_ROOT}/sdk/lib/ucrt/x86_64"
  "${XWIN_ROOT}/sdk/lib/um/x86_64")

# -idirafter keeps clang's own intrinsic headers (mmintrin.h, …) ahead of the
# MSVC CRT copies. -isystem would let the MSVC headers win and break SIMDe.
set(_isystem "")
foreach(dir ${_xwin_includes})
  string(APPEND _isystem " -idirafter \"${dir}\"")
endforeach()
set(_libpath "")
foreach(dir ${_xwin_libs})
  string(APPEND _libpath " -L\"${dir}\"")
  link_directories("${dir}")
endforeach()

set(CMAKE_C_FLAGS_INIT "-fuse-ld=lld-link${_isystem}")
set(CMAKE_CXX_FLAGS_INIT "-fuse-ld=lld-link${_isystem}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld-link${_libpath}")
set(CMAKE_STATIC_LINKER_FLAGS_INIT "")

set(CMAKE_FIND_ROOT_PATH "${XWIN_ROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
