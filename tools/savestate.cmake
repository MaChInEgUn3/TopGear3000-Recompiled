# SPDX-License-Identifier: GPL-3.0-or-later
#
# Save states inside one session (docs/DECISIONS.md, "Save states (in-session)"): the game-state
# modules' globals are gathered by the linker in two sections of their own
# (port/platform/savestate_pe.ld on Windows, savestate_elf.ld on Linux). The linker's features
# this needs (a script added to the default one with INSERT, input files chosen by name) are
# checked first on a small program; where the check fails the port is built without save states
# (F5/F9 do nothing, the state tests are skipped) rather than not at all.

option(TG3000_SAVE_STATES "In-session save states (F5 saves, F9 loads)" ON)
option(TG3000_STATE_FILES "Save states kept on disk between runs (needs TG3000_SAVE_STATES; turns off the program's address randomisation)" ON)

function(tg3000_enable_save_states target)
  if(NOT TG3000_SAVE_STATES)
    message(STATUS "Save states: off (TG3000_SAVE_STATES=OFF)")
    return()
  endif()
  if(WIN32)
    set(_script "${CMAKE_CURRENT_SOURCE_DIR}/port/platform/savestate_pe.ld")
    set(_toy_block "BLOCK(__section_alignment__) ")
  else()
    set(_script "${CMAKE_CURRENT_SOURCE_DIR}/port/platform/savestate_elf.ld")
    set(_toy_block "")
  endif()

  set(_dir "${CMAKE_CURRENT_BINARY_DIR}/savestate_check")
  file(MAKE_DIRECTORY "${_dir}")
  file(WRITE "${_dir}/tgsavedmod.c" "int tg_saved_data = 5;\nint tg_saved_bss[64];\n")
  file(WRITE "${_dir}/main.c" [=[
extern int tg_saved_data;
extern int tg_saved_bss[];
int other_data = 7;
extern char __tg3000_state_data_start[], __tg3000_state_data_end[];
extern char __tg3000_state_bss_start[], __tg3000_state_bss_end[];
static int in(const void* p, const char* a, const char* b) { return (const char*)p >= a && (const char*)p < b; }
int main(void) {
    return in(&tg_saved_data, __tg3000_state_data_start, __tg3000_state_data_end)
           && in(tg_saved_bss, __tg3000_state_bss_start, __tg3000_state_bss_end)
           && !in(&other_data, __tg3000_state_data_start, __tg3000_state_data_end)
           && tg_saved_data == 5 && tg_saved_bss[63] == 0 ? 0 : 1;
}
]=])
  # The same shape as the real script: one INSERT on Windows, one per section on Linux.
  set(_toy_data "  .tgdata ${_toy_block}:
  {
    __tg3000_state_data_start = .;
    *tgsavedmod.c.o*(.data .data.rel .data.rel.local)
    __tg3000_state_data_end = .;
  }
")
  set(_toy_bss "  .tgbss ${_toy_block}:
  {
    __tg3000_state_bss_start = .;
    *tgsavedmod.c.o*(.bss COMMON)
    __tg3000_state_bss_end = .;
  }
")
  if(WIN32)
    file(WRITE "${_dir}/check.ld" "SECTIONS
{
${_toy_data}${_toy_bss}}
INSERT AFTER .data;
")
  else()
    file(WRITE "${_dir}/check.ld"
      "SECTIONS
{
${_toy_data}}
INSERT AFTER .data;
SECTIONS
{
${_toy_bss}}
INSERT AFTER .bss;
")
  endif()
  try_run(_run_result _compile_result "${_dir}/build"
    SOURCES "${_dir}/main.c" "${_dir}/tgsavedmod.c"
    LINK_OPTIONS "-Wl,-T,${_dir}/check.ld"
    COMPILE_OUTPUT_VARIABLE _compile_out
  )
  if(NOT _compile_result OR NOT _run_result EQUAL 0)
    message(STATUS "Save states: off (the linker cannot place the saved modules' data: see docs/DECISIONS.md)")
    return()
  endif()
  message(STATUS "Save states: on (${_script})")
  target_link_options(${target} PRIVATE "-Wl,-T,${_script}")
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${_script}")
  set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/port/platform/savestate.c"
    APPEND PROPERTY COMPILE_DEFINITIONS TG3000_SAVE_STATES=1)

  # Phase 2 (docs/DECISIONS.md, "Save states, phase 2"): the slots kept on disk. A state holds
  # addresses, so the program must be at the same place in every run: not moved by address
  # randomisation (Windows: no dynamic base, its relocations kept so a system that forces
  # randomisation can still move it, which savestate.c then sees; Linux: not position-
  # independent), and the code whose frames a state holds built without the stack protector
  # (its canary is random per run: Ubuntu's GCC turns it on by default).
  if(NOT TG3000_STATE_FILES)
    message(STATUS "Save state files: off (TG3000_STATE_FILES=OFF): the slots are for the session only")
    return()
  endif()
  foreach(_t ${target} tg3000_logic tg3000_rom)
    target_compile_options(${_t} PRIVATE -fno-stack-protector)
  endforeach()
  if(WIN32)
    target_link_options(${target} PRIVATE "-Wl,--disable-dynamicbase" "-Wl,--enable-reloc-section")
  else()
    set_property(TARGET ${target} PROPERTY POSITION_INDEPENDENT_CODE OFF)
    target_link_options(${target} PRIVATE "-no-pie")
  endif()
  set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/port/platform/savestate.c"
    APPEND PROPERTY COMPILE_DEFINITIONS TG3000_STATE_FILES=1)
  message(STATUS "Save state files: on (the program at a fixed address)")
endfunction()
