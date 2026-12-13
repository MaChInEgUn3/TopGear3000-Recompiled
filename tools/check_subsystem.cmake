# SPDX-License-Identifier: GPL-3.0-or-later
# cmake -DEXE=tg3000.exe -P check_subsystem.cmake: fails unless the Windows program file is a window
# program (PE header: subsystem 2, at 0x5C past "PE\0\0"; 3 is a console program).
file(READ "${EXE}" _o OFFSET 60 LIMIT 4 HEX)
string(REGEX REPLACE "(..)(..)(..)(..)" "0x\\4\\3\\2\\1" _o "${_o}")
math(EXPR _at "${_o} + 92")
file(READ "${EXE}" _s OFFSET ${_at} LIMIT 2 HEX)
if(NOT _s STREQUAL "0200")
  message(FATAL_ERROR "${EXE}: subsystem bytes ${_s}, not 0200 (a window program)")
endif()
message(STATUS "${EXE}: a window program, no console window")
