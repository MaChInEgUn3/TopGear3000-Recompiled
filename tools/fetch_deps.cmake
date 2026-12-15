# SPDX-License-Identifier: GPL-3.0-or-later

# Fetches what the project downloads and does not keep in git (.gitignore, "/deps/*"):
# deps/SDL3 (built with the game) and deps/librashader/win (librashader.dll, loaded at run time
# next to the program). Run: cmake -P tools/fetch_deps.cmake

set(SDL3_TAG "release-3.4.16")

find_package(Git REQUIRED)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(DEPS_DIR "${REPO_ROOT}/deps")
set(SDL3_DIR "${DEPS_DIR}/SDL3")

if(EXISTS "${SDL3_DIR}")
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" -C "${SDL3_DIR}" describe --tags --exact-match
    RESULT_VARIABLE _git_res
    OUTPUT_VARIABLE _git_tag
    ERROR_VARIABLE _git_err
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if(_git_res EQUAL 0 AND _git_tag STREQUAL "${SDL3_TAG}")
    message(STATUS "SDL3 already at ${SDL3_TAG}")
  else()
    message(FATAL_ERROR
      "deps/SDL3 already exists at '${SDL3_DIR}' but is not at tag ${SDL3_TAG} "
      "(got '${_git_tag}'). Please delete deps/SDL3 by hand and re-run.")
  endif()
else()
  file(MAKE_DIRECTORY "${DEPS_DIR}")

  message(STATUS "Cloning SDL3 (${SDL3_TAG}) into ${SDL3_DIR}...")
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" clone --depth 1 --branch "${SDL3_TAG}"
      "https://github.com/libsdl-org/SDL.git" "${SDL3_DIR}"
    RESULT_VARIABLE _clone_res
  )
  if(NOT _clone_res EQUAL 0)
    message(FATAL_ERROR "Failed to clone SDL3 tag ${SDL3_TAG}")
  endif()
endif()

# librashader (MPL-2.0), the library that draws the RetroArch shader presets (slang_present.c):
# Windows x86_64 only, the release's optimized build, from the pin below. Only librashader.dll is
# unpacked, into deps/librashader/win/ (the build copies it next to the program). Linux has no
# prebuilt library upstream: the release workflow builds it from source (.github/workflows/build.yml).
set(LIBRASHADER_TAG "librashader-v0.12.0")
set(LIBRASHADER_URL
  "https://github.com/SnowflakePowered/librashader/releases/download/${LIBRASHADER_TAG}/librashader-x86_64-windows-v0.12.0-optimized.zip")
set(LIBRASHADER_SHA256 "521fe0f364bfa705883f9e99fb1733a3a24f0f403bcc5591b6b78f6cff289183")
set(LIBRASHADER_DIR "${DEPS_DIR}/librashader")
set(LIBRASHADER_WIN_DIR "${LIBRASHADER_DIR}/win")
set(LIBRASHADER_ZIP "${LIBRASHADER_DIR}/librashader-x86_64-windows-v0.12.0-optimized.zip")
set(LIBRASHADER_DLL "${LIBRASHADER_WIN_DIR}/librashader.dll")

if(EXISTS "${LIBRASHADER_DLL}")
  message(STATUS "librashader already in ${LIBRASHADER_WIN_DIR}")
else()
  file(MAKE_DIRECTORY "${LIBRASHADER_WIN_DIR}")

  message(STATUS "Downloading librashader (${LIBRASHADER_TAG}) into ${LIBRASHADER_DIR}...")
  file(DOWNLOAD "${LIBRASHADER_URL}" "${LIBRASHADER_ZIP}"
    EXPECTED_HASH SHA256=${LIBRASHADER_SHA256}
    SHOW_PROGRESS
    TLS_VERIFY ON
    STATUS _dl_status
  )
  list(GET _dl_status 0 _dl_code)
  if(NOT _dl_code EQUAL 0)
    list(GET _dl_status 1 _dl_why)
    message(FATAL_ERROR "Failed to download librashader: ${_dl_why}")
  endif()

  # the release's ZIP: only the DLL is kept (its .lib, .pdb, .h and .d are not needed, the
  # program loads it at run time through librashader_ld.h)
  file(ARCHIVE_EXTRACT INPUT "${LIBRASHADER_ZIP}"
    DESTINATION "${LIBRASHADER_WIN_DIR}"
    PATTERNS "librashader.dll"
  )
  if(NOT EXISTS "${LIBRASHADER_DLL}")
    message(FATAL_ERROR "librashader.dll is not in ${LIBRASHADER_ZIP}")
  endif()
endif()

# The library's licence text (MPL-2.0) goes with the DLL: the release's ZIP has none of the
# project's files in it, so it is fetched too, and the build copies it next to the program.
set(LIBRASHADER_LICENSE_URL
  "https://raw.githubusercontent.com/SnowflakePowered/librashader/${LIBRASHADER_TAG}/LICENSE.md")
set(LIBRASHADER_LICENSE_MD "${LIBRASHADER_DIR}/MPL-2.0.md")
if(EXISTS "${LIBRASHADER_LICENSE_MD}")
  message(STATUS "librashader's licence already at ${LIBRASHADER_LICENSE_MD}")
else()
  message(STATUS "Downloading librashader's licence into ${LIBRASHADER_LICENSE_MD}...")
  file(DOWNLOAD "${LIBRASHADER_LICENSE_URL}" "${LIBRASHADER_LICENSE_MD}"
    EXPECTED_HASH SHA256=69c15395f33bc9ce8e1d8b6cef42b7e49cdec4c6f5233d4b9cfc4bfa335f97f9
    SHOW_PROGRESS
    TLS_VERIFY ON
    STATUS _lic_status
  )
  list(GET _lic_status 0 _lic_code)
  if(NOT _lic_code EQUAL 0)
    # no half a file: an empty one would be packaged as if it were the licence
    file(REMOVE "${LIBRASHADER_LICENSE_MD}")
    list(GET _lic_status 1 _lic_why)
    message(FATAL_ERROR "Failed to download librashader's licence: ${_lic_why}")
  endif()
endif()
