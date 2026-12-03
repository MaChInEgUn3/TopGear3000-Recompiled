# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.24)
project(tg3000_port LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
# C++ only for the in-game menu (port/platform/overlay.cpp) and Dear ImGui under deps/imgui.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  message(FATAL_ERROR
    "MSVC is not supported because the decomp C uses __builtin_trap(). "
    "Use GCC or Clang (e.g. MinGW-w64 UCRT on Windows).")
endif()

file(GLOB TG3000_DECOMP_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/extern/tg3000-decomp/src/*.c"
)
if(NOT TG3000_DECOMP_SOURCES)
  message(FATAL_ERROR
    "extern/tg3000-decomp/src is empty. Run: git submodule update --init")
endif()

add_library(tg3000_logic STATIC ${TG3000_DECOMP_SOURCES})
target_include_directories(tg3000_logic PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/extern/tg3000-decomp/src"
)
target_compile_options(tg3000_logic PRIVATE -Wall -Wextra)

option(TG3000_SYSTEM_SDL "Use system-installed SDL3 instead of deps/SDL3" OFF)
if(TG3000_SYSTEM_SDL)
  # 3.4 or later: the tests read the bench's pictures with SDL_LoadPNG (--compare)
  find_package(SDL3 3.4 REQUIRED CONFIG)
else()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/deps/SDL3/CMakeLists.txt")
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/deps/SDL3" EXCLUDE_FROM_ALL)
  else()
    message(FATAL_ERROR
      "SDL3 not found in deps/SDL3. "
      "Run: cmake -P tools/fetch_deps.cmake (or configure with -DTG3000_SYSTEM_SDL=ON)")
  endif()
endif()

if(TARGET SDL3::SDL3-static)
  set(TG3000_SDL_TARGET SDL3::SDL3-static)
else()
  set(TG3000_SDL_TARGET SDL3::SDL3)
endif()

# Dear ImGui (MIT, vendored: deps/imgui/VERSION.txt), for the in-game menu only. Its own
# library, built with the compiler's default warnings: third-party code, kept unchanged.
set(TG3000_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui")
add_library(tg3000_imgui STATIC
  "${TG3000_IMGUI_DIR}/imgui.cpp"
  "${TG3000_IMGUI_DIR}/imgui_draw.cpp"
  "${TG3000_IMGUI_DIR}/imgui_tables.cpp"
  "${TG3000_IMGUI_DIR}/imgui_widgets.cpp"
  "${TG3000_IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
  "${TG3000_IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
)
target_include_directories(tg3000_imgui SYSTEM PUBLIC
  "${TG3000_IMGUI_DIR}"
  "${TG3000_IMGUI_DIR}/backends"
)
# No imgui.ini, no demo window; the SDL3 backend does the clipboard and the text input.
target_compile_definitions(tg3000_imgui PUBLIC
  IMGUI_DISABLE_DEMO_WINDOWS
  IMGUI_DISABLE_DEBUG_TOOLS
  IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
  IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
)
target_compile_options(tg3000_imgui PRIVATE -fno-exceptions -fno-rtti)
target_link_libraries(tg3000_imgui PUBLIC ${TG3000_SDL_TARGET})

# The version the in-game menu's About shows: git describe, else a VERSION file, else "unknown".
set(TG3000_VERSION "unknown")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" _tg3000_version_lines LIMIT_COUNT 1)
  if(_tg3000_version_lines)
    list(GET _tg3000_version_lines 0 TG3000_VERSION)
  endif()
endif()
find_package(Git QUIET)
if(GIT_FOUND)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" describe --tags --always --dirty
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    RESULT_VARIABLE _tg3000_git_res
    OUTPUT_VARIABLE _tg3000_git_out
    ERROR_QUIET
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if(_tg3000_git_res EQUAL 0 AND _tg3000_git_out)
    set(TG3000_VERSION "${_tg3000_git_out}")
  endif()
endif()
message(STATUS "tg3000 version (the menu's About): ${TG3000_VERSION}")

add_executable(tg3000
  port/main.c
  port/rom.c
  port/sha1.c
  port/platform/ignored.c
  port/platform/video_events.c
  port/platform/input.c
  port/platform/frame.c
  port/platform/report.c
  port/platform/settings.c
  port/platform/overlay.cpp
  port/platform/sound_sets.c
  port/sound/convert_audio.c
  port/sound/mixer.c
  port/sound/sequencer.c
  port/video/convert.c
  port/video/assets.c
  port/video/palette.c
  port/screens/menu_screen.c
  port/screens/results_screen.c
  port/screens/credits_screen.c
  port/screens/ending_screen.c
  port/screens/intro_screen.c
  port/screens/title_screen.c
  port/screens/champ_screen.c
  port/screens/shop_screen.c
  port/screens/ticker_screen.c
  port/screens/race_start_screen.c
  port/screens/race_screen.c
)
target_include_directories(tg3000 PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/port"
  "${CMAKE_CURRENT_SOURCE_DIR}/port/platform"
  "${CMAKE_CURRENT_SOURCE_DIR}/port/sound"
  "${CMAKE_CURRENT_SOURCE_DIR}/port/video"
  "${CMAKE_CURRENT_SOURCE_DIR}/port/screens"
)
target_compile_options(tg3000 PRIVATE -Wall -Wextra -Wpedantic)
target_compile_options(tg3000 PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
set_source_files_properties(port/platform/overlay.cpp PROPERTIES
  COMPILE_DEFINITIONS "TG3000_VERSION=\"${TG3000_VERSION}\""
)
target_link_libraries(tg3000 PRIVATE tg3000_logic tg3000_imgui ${TG3000_SDL_TARGET})
set_target_properties(tg3000 PROPERTIES WIN32_EXECUTABLE OFF)

if(MINGW)
  target_link_options(tg3000 PRIVATE -static)
endif()
if(UNIX)
  # The sound conversions and mixer use the C maths library.
  target_link_libraries(tg3000 PRIVATE m)
endif()

enable_testing()
add_test(NAME rom_sha1_selftest COMMAND tg3000 --selftest)
add_test(NAME game_smoke_title_card
  COMMAND tg3000 --screen title_card --frames 300 --expect-return
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
# The password display waits for any button: a scripted press must end it.
add_test(NAME game_smoke_password_press
  COMMAND tg3000 --screen password_show --frames 400 --press 120 --expect-return
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
# The title card drawn natively must stay the picture that matched the original pixel for pixel
# (frame 119 of the screen = the decomp bench's frame 180 of explore_options.txt; see
# docs/DECISIONS.md "The title card drawn natively"). Only its fingerprint is in the repository.
add_test(NAME game_picture_title_card
  COMMAND tg3000 --screen title_card --frames 125 --shot 119 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_title_card PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 119 picture hash 7c3658674cf68a42 brightness 15 drawn title_card"
)
# One screen after another: once the password display loads its own blocks, the title card's
# drawing must stop and password_show must be drawn instead (the port draws by the blocks each
# role holds, not by what was ever loaded).
add_test(NAME game_screen_sequence
  COMMAND tg3000 --screen title_card,password_show --frames 600 --press 420 --shot 330 - --expect-return
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_screen_sequence PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 330 picture hash [0-9a-f]+ brightness [0-9]+ drawn password_show"
)
# The password display from the original's own game memory (saved on the decomp's bench just
# before the screen, autopilot_60k.txt step 41070; a local file under notes/, never in git):
# frame 137 matched the original's picture pixel for pixel. Skipped where the file is absent.
add_test(NAME game_picture_password_show
  COMMAND tg3000 --wram notes/pw/wram_before_pw.bin --screen password_show --frames 140 --shot 137 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_password_show PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 137 picture hash 67be51b43114d1f5 brightness 15 drawn password_show"
)
# The main options menu from the original's own game memory (saved on the decomp's bench just
# before the screen, explore_options.txt step 2955; a local file under notes/, never in git):
# frame 132 matched the original's picture (step 3100, frame_03101.png) pixel for pixel.
# Skipped where the file is absent.
add_test(NAME game_picture_options
  COMMAND tg3000 --wram notes/opt/wram_before_opt.bin --screen options --frames 135 --shot 132 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_options PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 132 picture hash 818ba9b5248b7647 brightness 15 drawn options"
)
# The VS screen reached from the title/intro memory via the bench movie (explore_options /
# vs_race.txt, offset 403): frame 3788 matched the original's picture (step 4200,
# frame_04201.png) pixel for pixel. Skipped where the local WRAM file is absent.
add_test(NAME game_picture_vs
  COMMAND tg3000 --wram notes/opt/wram_before_title.bin --screen intro,options --movie extern/tg3000-decomp/tools/bench/movies/vs_race.txt --movie-offset 403 --fast --frames 3790 --shot 3788 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_vs PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3788 picture hash ad9e0aad0d4d3811 brightness 15 drawn vs"
)
# The password entry screen reached from the title/intro memory via the bench movie
# (explore_pw.txt, offset 403): frames 3132 and 3133 matched the original's pictures
# (steps 3550 and 3551, frame_03551.png and frame_03552.png) pixel for pixel.
# Skipped where the local WRAM file is absent.
add_test(NAME game_picture_password_entry
  COMMAND tg3000 --wram notes/opt/wram_before_title.bin --screen intro,options --movie extern/tg3000-decomp/tools/bench/movies/explore_pw.txt --movie-offset 403 --fast --frames 3135 --shot 3132 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_password_entry PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3132 picture hash bd2932edc0710119 brightness 15 drawn password_entry"
)
# The options submenu reached from the title/intro memory via the bench movie
# (explore_options.txt, offset 403, then offset 413 from frame 2554): frames 2775 and 2776
# matched the original's pictures (steps 3190 and 3191, frame_03191.png and frame_03192.png)
# pixel for pixel. Skipped where the local WRAM file is absent.
add_test(NAME game_picture_options_submenu
  COMMAND tg3000 --wram notes/opt/wram_before_title.bin --screen intro,options --movie extern/tg3000-decomp/tools/bench/movies/explore_options.txt --movie-offset 403 --movie-offset-from 2554 413 --fast --frames 2777 --shot 2775 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_options_submenu PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 2775 picture hash b288ee1fcad88168 brightness 15 drawn options"
)
# The results screen from the original's own game memory (saved on the decomp's bench just
# before the screen, autopilot_60k.txt step 16489; a local file under notes/, never in git):
# frames 73 and 74 matched the original's pictures (steps 16580 and 16581, frame_16582.png and
# frame_16583.png) pixel for pixel. Skipped where the local WRAM file is absent.
add_test(NAME game_picture_results
  COMMAND tg3000 --wram notes/res/wram_before_res.bin --screen results --fast --frames 74 --shot 73 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_results PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 73 picture hash 5124a4f2bbfb1ccb brightness 15 drawn results"
)
# The intro screen (zoom phase) from the title/intro memory: port frames 295 and 296 matched
# the original's pictures (steps 700 and 701, frame_00701.png and frame_00702.png) pixel for
# pixel. Skipped where the local WRAM file is absent.
add_test(NAME game_picture_intro_zoom
  COMMAND tg3000 --wram notes/opt/wram_before_title.bin --screen intro --fast --frames 296 --shot 295 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_intro_zoom PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 295 picture hash 5ad7d5ecba353d04 brightness 15 drawn intro"
)
# Regression only (not exactness): the intro's settle phase is 1 pixel off the original per
# frame (Mode 7 rounding, not copied from the chip; docs/DECISIONS.md). Locks the port's output.
add_test(NAME game_regression_intro_settle
  COMMAND tg3000 --wram notes/opt/wram_before_title.bin --screen intro --fast --frames 1316 --shot 1315 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_regression_intro_settle PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 1315 picture hash ed15392db6dbe6e0 "
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The intro screen (static lit title logo, $013E == 30) from the title/intro memory: port
# frames 2298 and 2299 matched the original's pictures (steps 2700 and 2701, frame_02701.png
# and frame_02702.png) pixel for pixel. Skipped where the local WRAM file is absent.
add_test(NAME game_picture_intro_logo
  COMMAND tg3000 --wram notes/opt/wram_before_title.bin --screen intro --fast --frames 2299 --shot 2298 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_intro_logo PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 2298 picture hash 757d5bd97fecbd24 brightness 15 drawn intro"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The title screen ($80:FBA5) from the original's own game memory (autopilot_60k.txt step
# 16662; a local file under notes/, never in git): port frame 40 matched the original's
# moving picture (step 16750, frame_16752.png) pixel for pixel. Skipped where absent.
add_test(NAME game_picture_title_screen
  COMMAND tg3000 --wram notes/title/wram_before_title_screen.bin --screen title --fast --frames 41 --shot 40 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_title_screen PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 40 picture hash 0fc0f3b53eced1c0 brightness 15 drawn title"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The title screen settled moment (bench steps 16865/16866, frame_16867.png/frame_16868.png):
# port frames 155..164 match pixel for pixel (0 of 57,344 pixels different).
add_test(NAME game_picture_title_settled
  COMMAND tg3000 --wram notes/title/wram_before_title_screen.bin --screen title --fast --frames 160 --shot 159 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_title_settled PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 159 picture hash 3df7e846c8aca260 brightness 15 drawn title"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The game's own start-up (decomp game_boot) then the intro, from nothing saved: the intro's zoom
# picture must be the one that matched the original pixel for pixel.
add_test(NAME game_boot_intro
  COMMAND tg3000 --screen boot,intro --fast --frames 300 --shot 295 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_boot_intro PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 295 picture hash 5ad7d5ecba353d04 "
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The intro reached the real way (boot, then the 3-second title card, then the intro; no buttons),
# against the bench's idle boot (notes/movies/intro_story, bench step = port frame + 152 or 153):
# frame 700 (the zoom, stars and typed text), 1790 (the green line sweeping down the picture, BG2
# scrolled by $017E) and 2500 (the curved window), each identical to the original.
foreach(_f 700 1790 2500)
  add_test(NAME game_picture_intro_boot_${_f}
    COMMAND tg3000 --fast --frames 2501 --shot ${_f} -
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
endforeach()
set_tests_properties(game_picture_intro_boot_700 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 700 picture hash 56b1dccf6c68dba1 brightness 15 drawn intro"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
set_tests_properties(game_picture_intro_boot_1790 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 1790 picture hash aed48b3f1f944e8a brightness 15 drawn intro"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
set_tests_properties(game_picture_intro_boot_2500 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 2500 picture hash d4b3ded169fb51e0 brightness 15 drawn intro"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# A tester's launch on planet 3 (track 3; report 20261202_155709, its memory at frame 120200 kept
# in notes/movies/user155709): the horizon's map in $7F:0FA0 is reused while the launch is on
# screen, so it is drawn from the pieces as the game sent them (it stopped on "unexpected Mode 2
# BG1 entry 0x00FF" before). Locks the port's own output (no bench picture of this launch).
add_test(NAME game_regression_launch_planet3
  COMMAND tg3000 --wram notes/movies/user155709/wram_120200.bin --screen title --fast --frames 301 --shot 300 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_regression_launch_planet3 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 300 picture hash 63eacafd23087ed8 brightness 15 drawn title"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The shop with every part at level 6 (a password; the decomp's tools/bench/movies/shop_parts6.txt, request AL):
# Engine's level picture read past its table and sent as is, the blue grid the
# original shows. Port frame 10735 = the bench's picture 10902 (offset 167), identical.
add_test(NAME game_picture_shop_level6
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/shop_parts6.txt --movie-offset 150 --fast --frames 10736 --shot 10735 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_level6 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 10735 picture hash 53961b0aef119273 brightness 15 drawn shop"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The championship lost (FAILED TO QUALIFY, $8A:C379; decomp race_lost.txt): the screen alone from the
# bench's memory at step 20412 (notes/movies/lost): port frames 9-229 each equal to a bench picture
# (20400-20700), the fade in step by step; frame 20 (brightness 6) and frame 120 (lit).
add_test(NAME game_picture_qualify_failed_fade
  COMMAND tg3000 --wram notes/movies/lost/wram_bench_20412.bin --screen lost --fast --frames 21 --shot 20 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_qualify_failed_fade PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 20 picture hash 824b83b8a509761b brightness 6 drawn qualify_failed"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_qualify_failed
  COMMAND tg3000 --wram notes/movies/lost/wram_bench_20412.bin --screen lost --fast --frames 121 --shot 120 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_qualify_failed PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 120 picture hash 62b8e858037856ca brightness 15 drawn qualify_failed"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# Mode 1's split screen (two_race.txt), identical to the original: the bench's memory at its NMI
# entries of steps 13000-13016 (notes/movies/two_race/s13000, bench_nmi_wram.sh, no firmware)
# handed over one a refresh at port frames 12800-12816; after 6 the port's pictures equal the
# bench's, 0 pixels, both views, HUD and objects (frames 12806-12830 checked). Frame 12816 = the
# bench's picture 13020.
set(_m1_handovers)
foreach(_s RANGE 13000 13016)
  math(EXPR _f "12800 + ${_s} - 13000")
  list(APPEND _m1_handovers --wram-at ${_f} notes/movies/two_race/s13000/wram_nmi_${_s}.bin)
endforeach()
add_test(NAME game_picture_two_view
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/two_race.txt --movie-offset 150 --fast --frames 12817 ${_m1_handovers} --shot 12816 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_two_view PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 12816 picture hash 965e9c126af00414 .*drawn race"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The VS race (race1.txt's title demo, the four-player split), identical to the original: the
# bench's memory at its NMI entries ($83:9721) of steps 20150-20166, cars moving (local,
# notes/movies/vs_nmi2, bench_nmi_wram.sh with the DSP-4 firmware) handed over one a refresh at
# port frames 19740-19756; every picture equals the bench's, 0 pixels, all four views, the HUD,
# the gap's markers and the objects. (Handed over later, the gap's progress bars keep a row the
# port's own run drew: the game never clears them, as on the console.) Frame 19756 = the bench's
# picture 20168.
add_test(NAME game_picture_vs_race
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race1.txt --movie-offset 150 --fast --frames 19757 --wram-chain notes/movies/vs_nmi2 20150 20166 19740 --shot 19756 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_vs_race PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 19756 picture hash 152d15f1e4104881 .*drawn race"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The VS race where a pair's two views have different road bands (bands_merge's masks $82/$8C/
# $02/$0C: one layer's colours only, each layer's tiles 16x16 from its own first band, mode bytes
# $19/$29 then $39): the bench's memory at every NMI entry of steps 19700-20618 (local,
# notes/movies/vs_full) handed over at port frames 19360-20278, so the objects' drawings the game
# sends follow the bench's too; pictures 20258-20280 equal the bench's 20602-20623, 0 pixels.
# Frame 20278 = the bench's picture 20618.
add_test(NAME game_picture_vs_race_bands
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race1.txt --movie-offset 150 --fast --frames 20279 --wram-chain notes/movies/vs_full 19700 20618 19360 --shot 20278 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_vs_race_bands PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 20278 picture hash 195b577f8e163708 .*drawn race"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# A tester's session (local, notes/movies/title_22fe.txt, --debug-report inputs, no offset): the
# championship to track 2's launch, whose horizon (planet handler 2) has one map word $22FE, an
# empty tile on palette 0 (port 32939): it draws nothing. Runs to 33000 with no stop.
add_test(NAME game_tester_launch_track2
  COMMAND tg3000 --movie notes/movies/title_22fe.txt --fast --frames 33000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_tester_launch_track2 PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The credits (ending_credits; the decomp's credits.txt, the DISPLAY CREDITS code, offset 150):
# every port frame compared equals the bench's, 0 pixels (lag 319/320): the fade-in, the text
# scrolling over two row changes (port 6084-6164 = bench 6403-6483), the last line and the
# fade-out (bench 9020-9200). Port 5430 = bench 5750 (fading in), 6120 = bench 6439; the second
# test runs on through the credits' end (9400) with no stop.
add_test(NAME game_picture_credits_fade_in
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/credits.txt --movie-offset 150 --fast --frames 5431 --shot 5430 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_credits_fade_in PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 5430 picture hash d8613a7008cdce96 brightness 12 drawn credits"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_credits_text
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/credits.txt --movie-offset 150 --fast --frames 9400 --shot 6120 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_credits_text PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6120 picture hash 172f08058a6e738c brightness 15 drawn credits"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The game's ending (ending_run, $8A:D017), from a test scaffold: --screen ending with the bench's
# memory at that PC (ending.txt step 26902, with the DSP-4 firmware; local notes/movies/ending_entry)
# and ending.txt's presses (--movie-offset 26917: the console's load is 15 frames longer). With the
# bench's memory at its NMI entries ($80:8807) handed over (local notes/movies/ending_nmi), every
# picture equals the bench's, 0 pixels: the first picture (steps 27690-27740 at port 773-823) and
# the second (28190-28240 at 1273-1323). Port 813 = bench 27730, 1313 = bench 28230. The third test
# runs the port's own ending into its credits (drawn at 3600).
add_test(NAME game_picture_ending_first
  COMMAND tg3000 --screen ending --wram notes/movies/ending_entry/wram_nmi_26902.bin --movie extern/tg3000-decomp/tools/bench/movies/ending.txt --movie-offset 26917 --fast --frames 814 --wram-chain notes/movies/ending_nmi 27690 27730 773 --shot 813 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ending_first PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 813 picture hash ef37b4fc7f314f9a brightness 15 drawn ending"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_ending_second
  COMMAND tg3000 --screen ending --wram notes/movies/ending_entry/wram_nmi_26902.bin --movie extern/tg3000-decomp/tools/bench/movies/ending.txt --movie-offset 26917 --fast --frames 1314 --wram-chain notes/movies/ending_nmi 28190 28230 1273 --shot 1313 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ending_second PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 1313 picture hash 81e6d55beaab360d brightness 15 drawn ending"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_ending_runs_to_credits
  COMMAND tg3000 --screen ending --wram notes/movies/ending_entry/wram_nmi_26902.bin --movie extern/tg3000-decomp/tools/bench/movies/ending.txt --movie-offset 26917 --fast --frames 6000 --shot 3600 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_ending_runs_to_credits PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3600 picture hash bc6428eac21fa272 brightness 15 drawn credits"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The hard level's ending (ending_hard.txt, its third picture: ending_scene2, NMI $80:FCE9), from the
# scaffold with the bench's memory at $8A:D017 (step 27394; local notes/movies/ending_hard_entry) and
# the presses at offset 27409. With the bench's memory at its NMI entries handed over (steps
# 29760-29830 at port 2351-2421, local notes/movies/ending_hard_nmi) every picture equals the
# bench's, 0 pixels; port 2391 = bench 29800. The second test runs the port's own hard ending into
# its credits (drawn at 4000) with no stop.
add_test(NAME game_picture_ending_third
  COMMAND tg3000 --screen ending --wram notes/movies/ending_hard_entry/wram_nmi_27394.bin --movie extern/tg3000-decomp/tools/bench/movies/ending_hard.txt --movie-offset 27409 --fast --frames 2392 --wram-chain notes/movies/ending_hard_nmi 29760 29800 2351 --shot 2391 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ending_third PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 2391 picture hash 3e9b5e310535ee2d brightness 15 drawn ending"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_ending_hard_runs_to_credits
  COMMAND tg3000 --screen ending --wram notes/movies/ending_hard_entry/wram_nmi_27394.bin --movie extern/tg3000-decomp/tools/bench/movies/ending_hard.txt --movie-offset 27409 --fast --frames 6500 --shot 4000 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_ending_hard_runs_to_credits PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 4000 picture hash 84140c98bb153944 brightness 15 drawn credits"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The first QoL, --split-smooth (docs/DECISIONS.md): the split race (local split_hold.txt: 1 PLAYER
# SPLIT, X held) with each view taking one refresh, the HUD one every other step; runs with no stop.
add_test(NAME game_split_smooth_runs
  COMMAND tg3000 --movie notes/movies/split_hold.txt --movie-offset 150 --fast --split-smooth --frames 8200
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_split_smooth_runs PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The race after a pause (local, notes/movies/pause_hold.txt: race1.txt, X held, Start at steps 9000
# and 9300): the step after it counts the pacing's refreshes, not 0 (docs/DECISIONS.md, "The race
# after a pause"); the speed goes on (82, 83, 85), the picture pinned with its digits.
add_test(NAME game_race_after_pause
  COMMAND tg3000 --movie notes/movies/pause_hold.txt --movie-offset 150 --fast --frames 9191 --shot 9190 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_after_pause PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9190 picture hash 0eb445b7523a3202 .*drawn race"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# Testers' shop sessions (local, notes/movies/shop_<report>.txt): the level pictures of Gearbox,
# Armor and Boost at level 4 (rows of the lists' tables at $81:BC16.., shop_item_icon_1-5), each
# stopped once as "an item picture not measured"; each runs past its stop, the shop drawn.
foreach(_r 20261203_160808 20261203_161156 20261203_161311)
  add_test(NAME game_tester_shop_${_r}
    COMMAND tg3000 --movie notes/movies/shop_${_r}.txt --fast --frames 11300
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_tester_shop_${_r} PROPERTIES
    FAIL_REGULAR_EXPRESSION "FATAL|unported"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# A tester's session (local, notes/movies/results_6520.txt): a race, its results, then a VS race;
# the VS load (vector $83:8623) starts with the results' pieces still current and their brightness
# byte rewritten (port 7829): the results screen is drawn only under the game's own NMI ($80:8807).
add_test(NAME game_tester_results_to_vs
  COMMAND tg3000 --movie notes/movies/results_6520.txt --fast --frames 9500
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_tester_results_to_vs PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# A tester's four-player session (local, notes/movies/vs_menu.txt): the menu's VS race, whose
# pairs' views have different road bands from its first seconds (port 3987); to 8000 with no stop.
add_test(NAME game_tester_vs_race
  COMMAND tg3000 --movie notes/movies/vs_menu.txt --fast --frames 8000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_tester_vs_race PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The whole game in the original's order (decomp game_main): boot, title card, intro, options menu.
add_test(NAME game_main_to_options
  COMMAND tg3000 --fast --frames 3400 --shot 3300 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_main_to_options PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3300 picture hash a312a352fc47767d brightness 15 drawn options"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The whole game with autopilot_60k.txt (offset 150) reaches the championship screen ($0008 = $B97B,
# split active): moment 0 (opening slide, port frame 3196 = bench frame_03373.png) and moment 1
# (settled menu, port frame 4215 = bench frame_04366.png), 0 of 57,344 pixels different each.
# Since decomp 20a8d34 (request Y: the menu's passes per frame) port 4215 = bench frame_04368.png,
# 0 pixels (the cursor's glow at the original's pace).
add_test(NAME game_main_movie_to_champ
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 150 --fast --frames 3200 --shot 3196 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_main_movie_to_champ PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3196 picture hash cfc758786a2a003f brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The opening slide with both halves moving (task 2's bar closing, task 1's slide): each half as
# its interrupt sent it; top = bench frame_03368.png, bottom = frame_03367.png, 0 pixels each (the
# one frame between the halves is the console's CPU time in the load, docs/DECISIONS.md).
add_test(NAME game_picture_champ_slide
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 150 --fast --frames 3195 --shot 3191 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_slide PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3191 picture hash 9b584f6e12e30411 brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_champ_menu
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 150 --fast --frames 4217 --shot 4215 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_menu PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 4215 picture hash 69a469188db7e5d0 brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The championship submenus reached with explore_menu.txt (offset 150): NAME entry ($80:C6D4,
# port frame 4648 = bench frame_04801.png, 0 of 57,344 pixels different) and CONTROL ($80:CB4A,
# port frame 5033 = bench frame_05186.png, 0 of 57,344 pixels different).
add_test(NAME game_picture_champ_name
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_menu.txt --movie-offset 150 --fast --frames 4650 --shot 4648 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_name PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 4648 picture hash 535429c768b6b085 brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_champ_controls
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_menu.txt --movie-offset 150 --fast --frames 5035 --shot 5033 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_controls PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 5033 picture hash fa3442e3f08884b4 brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The ticker after a race won in 1st (race_win.txt, decomp b0299fe): its zoom-in, the car's
# picture turned (Mode 7's matrix) while the centre walks. The port's race diverges from the
# bench's (DECISIONS), so the bench's memory at race loop step 1800 is handed over
# (notes/race/win/, made by tools/make_reference_memory.sh; local, never in git: skipped where
# absent). Port frame 11790 (mid-turn) = bench frame_12125.png, 11805 (a line past 34 object
# columns) = frame_12140.png, 12000 (turned, still) = frame_12334.png, 0 of 57,344 pixels each.
foreach(case "turning;11790;6ded601e3fb8e14d" "line_limit;11805;01fab447a45f0e85" "turned;12000;e2804e59372ca748")
  list(GET case 0 name)
  list(GET case 1 frame)
  list(GET case 2 hash)
  math(EXPR stop "${frame} + 1")
  add_test(NAME game_picture_ticker_zoom_${name}
    COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race_win.txt --movie-offset 150
            --movie-offset-from 6695 270 --movie-offset-from 11521 274
            --race-refresh-replay notes/race/win/race_refreshes.txt
            --wram-at 11521 notes/race/win/wram_race_wait.bin --fast --frames ${stop} --shot ${frame} -
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_picture_ticker_zoom_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "frame ${frame} picture hash ${hash} brightness 15 drawn ticker"
    FAIL_REGULAR_EXPRESSION "FATAL"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# The SPEED submenu ($80:CEE2, the speed unit) with tests/movies/champ_speed.txt (offset 150):
# port frame 4982 (12 frames after A: the panel's sprites already set, their drawings not sent,
# hidden behind the closed window's bars, BG2 priority 1) = bench frame_05134.png, and port
# frame 5250 (KPH chosen) = bench frame_05400.png, 0 of 57,344 pixels different each.
add_test(NAME game_picture_champ_speed_opening
  COMMAND tg3000 --movie tests/movies/champ_speed.txt --movie-offset 150 --fast --frames 4984 --shot 4982 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_speed_opening PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 4982 picture hash 7b8cb4e9ecef876d brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_champ_speed_kph
  COMMAND tg3000 --movie tests/movies/champ_speed.txt --movie-offset 150 --fast --frames 5252 --shot 5250 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_speed_kph PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 5250 picture hash ce9c8fefdff49efd brightness 15 drawn champ"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The pre-race screen (race_start_screen) reached with explore_menu.txt (offset 150), drawn
# before the NMI (one frame later than the other screens). The bar phase ($E175): port frame 6563
# = bench frame_06716.png; the opening course view ($E28C): port frame 6585 = bench
# frame_06751.png; the open view with the meter, the planets' shadows, the discs and the viewport
# scroll: port frame 6598 (input re-aligned at 6571 for the console's longer load) = bench
# frame_06764.png. 0 of 57,344 pixels different each.
add_test(NAME game_picture_racestart_bar
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_menu.txt --movie-offset 150 --fast --frames 6564 --shot 6563 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_bar PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6563 picture hash 426fab719584a2b9 brightness 15 drawn race_start"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_racestart_opening
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_menu.txt --movie-offset 150 --fast --frames 6586 --shot 6585 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_opening PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6585 picture hash 03f03bcb14946a62 brightness 15 drawn race_start"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_racestart_open
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_menu.txt --movie-offset 150 --movie-offset-from 6571 163 --fast --frames 6599 --shot 6598 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_open PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6598 picture hash 91186d6108968d80 brightness 15 drawn race_start"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The pre-race screen with the camera moving, the leader lines sliding and their glow
# (explore_pw.txt, offset 150): port frame 6544 = bench frame_06710.png, 0 pixels different.
add_test(NAME game_picture_racestart_camera
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_pw.txt --movie-offset 150 --fast --frames 6545 --shot 6544 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_camera PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6544 picture hash 72890bfe6ba233c8 brightness 15 drawn race_start"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The shop (shop_screen, two tasks, NMI target $B97B) reached with explore_shop.txt (offset 150).
# Port frame N = bench frame_(N+169).png: the list of upgrade kinds, port 6333 = frame_06502.png;
# the fade-in at brightness 5, port 5750 = frame_05919.png. With the input re-aligned at 5800 for
# the console's longer loads: the Engine list's item screen, port 8333 = frame_08502.png; an item
# sliding out while its text is cleared, port 8274 = frame_08443.png. 0 of 57,344 pixels each.
add_test(NAME game_picture_shop_list
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_shop.txt --movie-offset 150 --fast --frames 6335 --shot 6333 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_list PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6333 picture hash 07e5bd796ae4e4b9 brightness 15 drawn shop"
)
# Leaving an item screen (decomp request Q, fixed in 6c6bd22): list 6's item viewed, Up leaves to
# the list at bench step 9100, A opens the item again at 9500 (notes/movies/shop_leave_jump.txt,
# local; skipped where absent). Before the fix the port stayed on the item for good. The screen
# changes at the bench's steps (lag 151 both times); the pictures differ from the bench's by
# 32-250 pixels at the caret and the turning icon, as on the other item screens. The hash is the
# port's own picture of the list at port 9200 (84 pixels off bench 9351's): it pins the return
# (with decomp 6ec8da5, before the fix, the same frame hashes c8d9e347da58db0d, the item).
add_test(NAME game_shop_leave_runs
  COMMAND tg3000 --movie notes/movies/shop_leave_jump.txt --movie-offset 150 --fast --frames 9800 --shot 9200 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_shop_leave_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9200 picture hash feb86b14271e3922 brightness 15 drawn shop"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_picture_shop_fade
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_shop.txt --movie-offset 150 --fast --frames 5752 --shot 5750 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_fade PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 5750 picture hash e0051b651e9b64b5 brightness 5 drawn shop"
)
add_test(NAME game_picture_shop_item
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_shop.txt --movie-offset 150 --movie-offset-from 5800 166 --fast --frames 8335 --shot 8333 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_item PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 8333 picture hash 9ad5cbc49db376e2 brightness 15 drawn shop"
)
add_test(NAME game_picture_shop_slide
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_shop.txt --movie-offset 150 --movie-offset-from 5800 166 --fast --frames 8276 --shot 8274 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_slide PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 8274 picture hash bee0ba722836bffc brightness 15 drawn shop"
)
set_tests_properties(game_picture_shop_list game_picture_shop_fade game_picture_shop_item game_picture_shop_slide PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# States closed with the port's own test movies (local files under notes/movies/, never in git:
# skipped where absent; docs/DECISIONS.md, "Closing the unmeasured stops"). Each frame below was
# compared with the decomp's bench picture named: 0 of 57,344 pixels different.
# The pre-race screen's animated planet (scenery kind 2, $0700 not 0): star names typed on the
# password screen. KRAZ (track $2A): port 6340 = bench frame_06505.png (the camera moving, the
# big planet turning), port 6600 = frame_06765.png (at rest); VEGA 5 (track $23, kind $8002):
# port 6500 = frame_06665.png.
add_test(NAME game_picture_racestart_kraz_moving
  COMMAND tg3000 --movie notes/movies/star_kraz.txt --movie-offset 150 --fast --frames 6341 --shot 6340 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_kraz_moving PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6340 picture hash c758bcf984d85a08 brightness 15 drawn race_start"
)
add_test(NAME game_picture_racestart_kraz
  COMMAND tg3000 --movie notes/movies/star_kraz.txt --movie-offset 150 --fast --frames 6601 --shot 6600 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_kraz PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6600 picture hash d18728c2ec08efee brightness 15 drawn race_start"
)
add_test(NAME game_picture_racestart_vega5
  COMMAND tg3000 --movie notes/movies/star_vega5.txt --movie-offset 150 --fast --frames 6501 --shot 6500 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_racestart_vega5 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 6500 picture hash ca7899eec4f25122 brightness 15 drawn race_start"
)
# The shop's special lists 6-8 ($97:8000), difficulty variant 2 and KRAZ, each item viewed and
# bought: Jump, Attractor, Warp at port 9296 = bench frame_09475.png each.
add_test(NAME game_picture_shop_jump
  COMMAND tg3000 --movie notes/movies/shop_buy_jump.txt --movie-offset 150 --fast --frames 9297 --shot 9296 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_jump PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9296 picture hash e379b74147d748d3 brightness 15 drawn shop"
)
add_test(NAME game_picture_shop_attractor
  COMMAND tg3000 --movie notes/movies/shop_buy_attractor.txt --movie-offset 150 --fast --frames 9297 --shot 9296 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_attractor PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9296 picture hash 143b1cf73f6be62c brightness 15 drawn shop"
)
add_test(NAME game_picture_shop_warp
  COMMAND tg3000 --movie notes/movies/shop_buy_warp.txt --movie-offset 150 --fast --frames 9297 --shot 9296 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_warp PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9296 picture hash e99f8b4174e01215 brightness 15 drawn shop"
)
# The shop's list 9 (Infra-Red), since decomp fb43adc (request R): its item view before the purchase
# (port 8964 = bench frame_09142.png) and after it (port 9296 = bench frame_09475.png), 0 pixels.
add_test(NAME game_picture_shop_infrared_view
  COMMAND tg3000 --movie notes/movies/shop_buy_infrared.txt --movie-offset 150 --fast --frames 8965 --shot 8964 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_infrared_view PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 8964 picture hash f578485c47971dd7 brightness 15 drawn shop"
)
add_test(NAME game_picture_shop_infrared
  COMMAND tg3000 --movie notes/movies/shop_buy_infrared.txt --movie-offset 150 --fast --frames 9297 --shot 9296 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_infrared PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9296 picture hash 3673b9976b4e7058 brightness 15 drawn shop"
)
# The two-player championship's opening, both halves lit (2 PLAYERS): port 3278 = bench
# frame_03454.png.
add_test(NAME game_picture_champ_two_players
  COMMAND tg3000 --movie notes/movies/two_probe.txt --movie-offset 150 --fast --frames 3279 --shot 3278 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_two_players PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 3278 picture hash 0706ae273b40816d brightness 15 drawn champ"
)
# The two-player shop, both halves lit (the decomp's check movie two_race.txt, offset 150; its
# "2:" lines drive controller 2): port 9040's top half = bench
# frame_09209.png and its bottom half = frame_09210.png, 0 pixels each (docs/DECISIONS.md, "The
# two-player shop").
add_test(NAME game_picture_shop_two_players
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/two_race.txt --movie-offset 150 --fast --frames 9041 --shot 9040 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_shop_two_players PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 9040 picture hash dc05bfea35bc9405 brightness 15 drawn shop"
)
# The two-player ticker after the race, both halves lit (two_race.txt again, through the race to
# its end): port 19330 was bench frame_19773.png, 0 pixels (docs/DECISIONS.md, "The two-player
# ticker"). Since decomp request AM a mode 1 step takes 2N refreshes and the race plays out a
# little differently: port 19440 is 168 pixels off that picture (the race's own numbers); this
# locks the port's own output until a hand-over rig compares it again.
add_test(NAME game_picture_ticker_two_players
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/two_race.txt --movie-offset 150 --fast --frames 19441 --shot 19440 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ticker_two_players PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 19440 picture hash c50a9438be3e6248 brightness 15 drawn ticker"
)
set_tests_properties(game_picture_ticker_two_players game_picture_racestart_kraz_moving game_picture_shop_two_players game_picture_racestart_kraz game_picture_racestart_vega5 game_picture_shop_jump game_picture_shop_attractor game_picture_shop_warp game_picture_shop_infrared_view game_picture_shop_infrared game_picture_champ_two_players PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
set_tests_properties(game_smoke_title_card game_smoke_password_press game_picture_title_card game_screen_sequence game_picture_password_show game_picture_options game_picture_vs game_picture_password_entry game_picture_options_submenu game_picture_results game_picture_intro_zoom PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# Sound set 1 (menus): load via sound_load_menu(DP, 1) and convert BRR samples to 16-bit PCM.
add_test(NAME sound_set_menu
  COMMAND tg3000 --screen sound_menu --fast --frames 20 --expect-return
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(sound_set_menu PROPERTIES
  PASS_REGULAR_EXPRESSION "sound set: songs 2512 B, instruments 1066 B, samples 9, total pcm 51584 samples"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The native player on the menus' set (docs/DECISIONS.md, "The native sound player (set 1)"):
# the set-1 song from its start (port frame 12) for 1,600 steps, with the menus' effects asked at
# the steps where the original played them on the decomp's bench (autopilot_60k.txt, song start
# at bench frame 15861: $13 at step 1251, $11 at 1342..1442, $13 at 1492). Every key-on, cut,
# let-go and pitch change matched the bench's voice report (838 of 838 events, all 1,597 steps).
# Only the events' fingerprint is in the repository.
add_test(NAME sound_menu_events
  COMMAND tg3000 --screen boot,sound_menu --fast --frames 1612
    --sound-effect 1263 0x13 --sound-effect 1354 0x11 --sound-effect 1374 0x11
    --sound-effect 1394 0x11 --sound-effect 1414 0x11 --sound-effect 1434 0x11
    --sound-effect 1454 0x11 --sound-effect 1504 0x13
    --sound-events "${CMAKE_CURRENT_BINARY_DIR}/sound_menu_events.txt"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(sound_menu_events PROPERTIES
  PASS_REGULAR_EXPRESSION "sound events: 863, fingerprint 731d1e1223e0f496"
  FAIL_REGULAR_EXPRESSION "FATAL"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The mixer renders the menus' music headless into a WAV in the build directory (never in git);
# nothing may reach the output clamp (docs/DECISIONS.md, "The mixer's output level").
add_test(NAME sound_menu_wav
  COMMAND tg3000 --screen boot,sound_menu --fast --frames 600 --sound-effect 300 0x12
    --sound-wav "${CMAKE_CURRENT_BINARY_DIR}/sound_menu.wav"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(sound_menu_wav PROPERTIES
  PASS_REGULAR_EXPRESSION "sound wav: 479210 frames at 48000 Hz written, peak 0[.][0-9]+, clipped 0"
  FAIL_REGULAR_EXPRESSION "FATAL"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The native player on the intro's set (set 0) through the whole game (game_main, autopilot_60k.txt
# offset 150): the song starts at port frame 253 (bench frame 369); up to port frame 3000 (step
# 2747, before the first menu effect) every key-on, cut and let-go matched the bench's voice
# report (2,273 of 2,273 events).
add_test(NAME sound_set0_events_game_main
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 150
    --fast --frames 3000 --sound-events "${CMAKE_CURRENT_BINARY_DIR}/sound_set0_events.txt"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(sound_set0_events_game_main PROPERTIES
  PASS_REGULAR_EXPRESSION "sound events: 2290, fingerprint a9b08e203a7a5a8c"
  FAIL_REGULAR_EXPRESSION "FATAL"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The race sets (docs/DECISIONS.md, "The native sound player: the race sets"): the test scaffold
# `sound_setN` loads set N with the game's own loader and plays its song alone for 9,100 frames
# (more than one loop of each song). Sets 3-6: the music voices (0-3) matched the bench's voice
# report event for event over autopilot_60k.txt's races (the songs' voices are never taken by an
# effect); sets 2 and 7 are not reached by any bench movie (fingerprint only, not compared).
foreach(pair "2;6305 ba5c18e2c8600139" "3;4458 43da7196191417da" "4;4594 31fb59949c8fc1c5"
             "5;5499 4f2171afccf00310" "6;4300 c4d8d2038e085ea6" "7;11 08c7e5c40f909d5f")
  list(GET pair 0 set)
  list(GET pair 1 expect)
  string(REPLACE " " ", fingerprint " expect "${expect}")
  add_test(NAME sound_set${set}_song_events
    COMMAND tg3000 --screen boot,sound_set${set} --fast --frames 9100
      --sound-events "${CMAKE_CURRENT_BINARY_DIR}/sound_set${set}_song_events.txt"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(sound_set${set}_song_events PROPERTIES
    PASS_REGULAR_EXPRESSION "sound events: ${expect}"
    FAIL_REGULAR_EXPRESSION "FATAL"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# A whole race's sound as the original's driver heard it: the scaffold loads the race's set, then
# the messages the original sent from its song request to the race's end (recorded on the
# decomp's bench, autopilot_60k.txt; a local file under notes/, skipped where absent) replace the
# port's own. Music, engine, race effects and echo: every key-on, cut, let-go, pitch and volume
# change and echo setting identical to the bench's voice report (set 3: 7,440 of 7,440 events;
# set 4: 10,986; set 5: 11,047; set 6: 11,262).
foreach(race "3;8094;7740;7861 3af30fc4a9a95e42" "4;17574;10990;11562 3cf9b22e9c9110f1"
             "5;30292;9702;11610 b4927be987bda54a" "6;41951;10621;12154 ed464e59376f245d")
  list(GET race 0 set)
  list(GET race 1 from)
  list(GET race 2 frames)
  list(GET race 3 expect)
  string(REPLACE " " ", fingerprint " expect "${expect}")
  add_test(NAME sound_race_set${set}_replay
    COMMAND tg3000 --screen boot,sound_set${set} --fast --frames ${frames}
      --sound-replay notes/sound/seq_tools/replay/race_set${set}_${from}.txt
      --sound-events "${CMAKE_CURRENT_BINARY_DIR}/sound_race_set${set}_replay.txt"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(sound_race_set${set}_replay PROPERTIES
    PASS_REGULAR_EXPRESSION "sound events: ${expect}"
    FAIL_REGULAR_EXPRESSION "FATAL"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# The one-player race from the original's own game memory at race_wrapper ($82:8342, dumped on the
# decomp's bench by tools/make_reference_memory.sh; a local file under notes/, never in git): since
# decomp e152ffc (the one-player race's DSP-4 commands all native) the whole race runs, with no
# pads, to race_wrapper's return. Skipped where the file is absent.
add_test(NAME game_race_runs
  COMMAND tg3000 --wram notes/race/wram_before_race.bin --screen race --fast --frames 9000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "screen race returned at frame 8259 \\(game frame counter 8258\\)"
  FAIL_REGULAR_EXPRESSION "FATAL"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# Race pacing (docs/DECISIONS.md, "Race pacing"). The setting: 2 (default) or 3 screen
# refreshes per race step; any other value is refused (no ROM needed).
foreach(bad 1 4 2x)
  add_test(NAME port_race_refreshes_refuses_${bad} COMMAND tg3000 --race-refreshes ${bad})
  set_tests_properties(port_race_refreshes_refuses_${bad} PROPERTIES
    PASS_REGULAR_EXPRESSION "--race-refreshes: ${bad} is not allowed")
endforeach()
# With 3 refreshes a step, or the original's recorded counts: the game's physics take the
# refreshes a step took ($00BA), so the race's course and length change with them.
add_test(NAME game_race_runs_paced_3
  COMMAND tg3000 --wram notes/race/wram_before_race.bin --screen race --fast --frames 9000 --race-refreshes 3
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_runs_paced_3 PROPERTIES
  PASS_REGULAR_EXPRESSION "screen race returned at frame 8095 \\(game frame counter 8094\\)"
  FAIL_REGULAR_EXPRESSION "FATAL"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
add_test(NAME game_race_runs_refresh_replay
  COMMAND tg3000 --wram notes/race/wram_before_race.bin --screen race --fast --frames 9000
          --race-refresh-replay notes/race/race_refreshes.txt
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_runs_refresh_replay PROPERTIES
  PASS_REGULAR_EXPRESSION "screen race returned at frame 8231 \\(game frame counter 8230\\)"
  FAIL_REGULAR_EXPRESSION "FATAL"
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The race loop's wait alone (race_frame_wait), from the original's memory at that wait with the
# frame requested (notes/race/wram_race_wait.bin, loop step 300 on, autopilot_60k.txt with the
# DSP-4 firmware; made by tools/make_reference_memory.sh with DSP4_FIRMWARE): one step's
# refreshes, each a whole race NMI (the first takes the frame), counted by the game in $00BA.
# With the recording, the wait takes step 2's recorded count (3, the file's second line).
foreach(case "default;;2" "3;--race-refreshes;3" "replay;--race-refresh-replay;3")
  list(GET case 0 name)
  list(GET case 1 opt)
  list(GET case 2 expect)
  set(arg "")
  if(name STREQUAL "3")
    set(arg 3)
  elseif(name STREQUAL "replay")
    set(arg notes/race/race_refreshes.txt)
  endif()
  add_test(NAME game_race_wait_${name}
    COMMAND tg3000 --wram notes/race/wram_race_wait.bin --screen race_wait --fast --frames 30 ${opt} ${arg}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_race_wait_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "race wait: ${expect} refreshes, .00BA ${expect}, .00B8 0001 -> 0000"
    FAIL_REGULAR_EXPRESSION "FATAL"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# The race drawn: the sky, horizon and HUD, the road and the objects (docs/DECISIONS.md, "The
# race's sky and HUD drawn", "The race's road drawn" and "The race's objects drawn"): against the
# bench's pictures, the bench's stand-in DSP-4, not the console (autopilot_60k.txt's first race,
# track $00; the pictures and memories made at decomp 8d66b47; where both exist, byte-equal to
# 17dab56's and to 27aa5bd's). The port's race is the bench's in gameplay only after the bench's
# memory is handed over at a wait (--wram-at, a recording; step 1 differs: notes/probe/RACE.md
# section 21), so each test starts at race_wrapper, hands over at loop step k's wait (port frame
# F_k, pads re-aligned there) and compares one picture, port frame F = bench frame_(F + 8030 or
# 8031).png, only the pixels the screen draws (the BG3 cells never sent are not: the count is
# pinned so a blank never passes). Local files under notes/race/handover/; skipped where absent.
# The frames were chosen among those without HUD or second-road colour residue (DECISIONS). The
# objects match the bench's at 8 of the 10; at curve and hill the drawings and colours are the
# bench's word for word and the sprite table the game built is not (curve: a rival car 1 line
# lower and a shadow more; hill: a shadow less), as RACE.md section 21 found for the sprite
# tables over the whole race (the bench's stand-in's own: where the port differs from it, it
# mostly equals the firmware run); pinned at their counts. many_sprites has lines with 33 or more
# sprites (the first 32 in table order show: without that rule it is 6 pixels off). busy and
# busy_later are the busiest bench pictures (124 of 126 sprites on screen): there the port's
# objects' drawings and colours equal the bench's video memory word for word (4,976 and 4,224
# words) and its sprite table differs in 11 and 26 entries (rival cars and shadows placed
# elsewhere), the curve/hill cause; pinned at their counts. Cases: name, hand-over step, F_k,
# movie offset, frame, bench picture, pixels, differing.
foreach(case
    "fade;2;89;8026;145;08175;56448;0"          # brightness 6, the horizon from $1536
    "lit;2;89;8026;400;08430;56448;0"           # the horizon from $153A
    "lit_later;2;89;8026;800;08830;56576;0"     # the second road's first row (BG2 in window 1 = 2)
    "hill;744;1995;8027;2009;10040;56704;22 differ .first at 214,113."   # a hill: first band at 110, 28 bands, $A968 rows
    "sky_long;621;1668;8027;1677;09708;56704;0" # sky past 127 rows ($83:A7D8), no horizon; second road
    "crest;700;1880;8027;1885;09916;56704;0"    # rows from $83:A968 (the road's map rows, 8x8)
    "straight;1644;4500;8027;4506;12537;56704;0" # the road straight: H 384 on every road row
    "curve;847;2286;8027;2291;10322;56704;36 differ .first at 252,177."  # a sharp curve: road rows' H 144..369
    "second_road;2738;7511;8027;7515;15546;56640;0" # 23 rows of the second road whole (BG2)
    "few_bands;640;1719;8027;1722;09753;56704;0" # 4 bands from 186; a 19-row horizon under a long sky
    "many_sprites;2;89;8026;153;08183;56448;0"  # lines with more than 32 sprites
    "busy;1175;3215;8027;3223;11254;56704;177 differ .first at 127,154."      # 124 sprites on screen
    "busy_later;2453;6767;8027;6773;14804;56640;41 differ .first at 101,181.") # 124 sprites on screen
  list(GET case 0 name)
  list(GET case 1 step)
  list(GET case 2 at)
  list(GET case 3 offset)
  list(GET case 4 frame)
  list(GET case 5 picture)
  list(GET case 6 pixels)
  list(GET case 7 differing)
  if(differing STREQUAL "0")
    set(differing "0 differ")
  endif()
  math(EXPR stop "${frame} + 1")
  add_test(NAME game_picture_race_${name}
    COMMAND tg3000 --wram notes/race/wram_before_race.bin --screen race --fast --frames ${stop}
            --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 7903
            --movie-offset-from ${at} ${offset} --race-refresh-replay notes/race/race_refreshes_tape.txt
            --wram-at ${at} notes/race/handover/wram_step${step}_wait.bin
            --compare ${frame} notes/race/handover/frame_${picture}.png
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_picture_race_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "frame ${frame} drawn race compared ${pixels} of 57344 pixels with the reference: ${differing}"
    FAIL_REGULAR_EXPRESSION "FATAL"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# Two-task kernel (decomp request D, step 1): the ticker screen runs from saved game memory
# (a local file under notes/, never in git) and returns by itself. Skipped where absent.
add_test(NAME game_ticker_runs
  COMMAND tg3000 --wram notes/tick/wram_before_tick.bin --screen ticker --fast --frames 800 --expect-return
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_ticker_runs PROPERTIES
  PASS_REGULAR_EXPRESSION "screen ticker returned at frame "
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# The ticker drawn natively (two tasks, Mode 7 top half) from the same saved memory: port frame F
# = bench frame_(F+15868).png, all 625 frames 0 of 57,344 pixels different. Pinned: a fade-in
# frame (23, brightness 11: frame_15891.png), the lit result text (142: frame_16010.png) and a
# "SECRET BONUS" text from bank $81 (382: frame_16250.png).
add_test(NAME game_picture_ticker_fade
  COMMAND tg3000 --wram notes/tick/wram_before_tick.bin --screen ticker --fast --frames 24 --shot 23 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ticker_fade PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 23 picture hash 5e82fbd5960c8541 brightness 11 drawn ticker"
)
add_test(NAME game_picture_ticker
  COMMAND tg3000 --wram notes/tick/wram_before_tick.bin --screen ticker --fast --frames 143 --shot 142 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ticker PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 142 picture hash 82eea19a0fbb1fd8 brightness 15 drawn ticker"
)
add_test(NAME game_picture_ticker_bonus
  COMMAND tg3000 --wram notes/tick/wram_before_tick.bin --screen ticker --fast --frames 383 --shot 382 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ticker_bonus PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 382 picture hash e74ddcb2681d7ab6 brightness 15 drawn ticker"
)
set_tests_properties(game_picture_ticker_fade game_picture_ticker game_picture_ticker_bonus PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
# After the race (docs/DECISIONS.md, "After the race: the whole-game movies' next stops"). The
# references are the decomp's bench with the DSP-4 firmware (the race's length, and so every
# later step, depends on the chip). Each pinned frame matched one bench picture only, 0 of
# 57,344 pixels different.
# race1.txt: no input in the race; the ticker after the port's own race, port 16080 =
# frame_16409.png (lag 329).
add_test(NAME game_picture_ticker_after_race
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race1.txt --movie-offset 150 --fast --frames 16082 --shot 16080 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ticker_after_race PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 16080 picture hash df657edd8a49de65 brightness 11 drawn ticker"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# race1.txt then waits at the title, whose demo is a VS race ($03DC = $2002, bench step 19412; the
# port's 19137). Since decomp 9b02d0e the VS race runs whole (its wrapper's NMI $83:8623, its NMI
# $83:9721, its DSP-4 all native; nothing of it drawn), the demo ends, and the title's next demo
# is mode 1 (a split race against the computer). Since decomp 5a81f9b mode 1 runs in C (nothing
# of it drawn); the decomp's requests AB..AE (d6beefc..27aa5bd: the negative curve $82:E7D4,
# player 2's road shift by place and its other handlers, its settle's negative row flags)
# converted the rest the movie reaches: since 27aa5bd it runs to 100000 with no stop (the title's
# demos in turn). The test runs it to 60000 (about a minute).
add_test(NAME game_race1_runs_title_demos
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race1.txt --movie-offset 150 --fast --frames 60000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race1_runs_title_demos PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# autopilot_60k.txt as the console ran its race: the original's refresh counts for that race
# (local file) and its driving inputs re-aligned to the race loop (from port 7800 the movie's
# step is the port's frame + 271). The random state before the title's demo pick then equals
# the bench's ($0110 = $2965/$EF30 at port 20031, bench step 20301), the pick is the bench's VS
# race ($03DC = $2002), and since decomp 9b02d0e the VS demo runs; since 121b542 (request AI) the
# held button leaves it as on the bench (port back at the menu by 20300). The movie's later presses
# then fall elsewhere: the port does not reach the championship's race 2.
# With no stop to frame 62000 (checked once); the test runs past the demo's start. (With the default pacing the pick differs: mode 1, $82:89B5, at port 20214.)
add_test(NAME game_autopilot_runs_vs_demo
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 150 --movie-offset-from 7800 271 --race-refresh-replay notes/race/race_refreshes.txt --fast --frames 21000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_autopilot_runs_vs_demo PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# explore_buy.txt re-aligned after the race (from port 16000 the movie's step is the port's frame
# + 309): the title's taps now set difficulty 2 ($03DC = $0210, port 16732 = bench step 17041) and
# open a second championship (port 17146 = 17454); its opening, port 17185 = frame_17521.png.
add_test(NAME game_picture_champ_after_race
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_buy.txt --movie-offset 150 --movie-offset-from 16000 309 --fast --frames 17187 --shot 17185 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_champ_after_race PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 17185 picture hash ffdc85b56cbdbfff brightness 15 drawn champ"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# race1_again.txt (local, notes/movies/): race1.txt, then its menu path once more after the race
# (championship, track description, shop, race 2, its ticker); re-aligned from port 16000 (+325).
# The ticker after race 2, port 29390 = frame_29816.png (lag 426).
add_test(NAME game_picture_ticker_after_race2
  COMMAND tg3000 --movie notes/movies/race1_again.txt --movie-offset 150 --movie-offset-from 16000 325 --fast --frames 29392 --shot 29390 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_ticker_after_race2 PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 29390 picture hash 864abcd8c9dc237c brightness 12 drawn ticker"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# The same movie with the default pacing: the title's demo pick is mode 1 (the random state after
# the race is the port's own). Until decomp 121b542 (request AI) that demo ran whole with X held
# and a car took a track object ($93:801E, request AF); since then the held button ends it at
# once, as on the console, and no movie reaches $93:801E (DECISIONS "Race pacing"). No stop to 60000.
add_test(NAME game_autopilot_runs_mode1_demo
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/autopilot_60k.txt --movie-offset 150 --fast --frames 60000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_autopilot_runs_mode1_demo PROPERTIES
  PASS_REGULAR_EXPRESSION "race: mode 1's pieces loaded"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# Mode 1's (the two-view race's) load recognised piece by piece in its own order (assets.c,
# race2_note_upload: font, HUD map halves from $8F:852E, road, dots, then the track's tiles; the
# markers' run), then its NMIs' and the split's sends checked to the race's end (two_race.txt:
# the race, the two-player ticker after it). race_debug_m1.txt (decomp 14af9dd): INFODATA, mode 1,
# Select in the race: the track select, then the race again on the chosen track, a second load.
add_test(NAME game_race_two_view_loads
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/two_race.txt --movie-offset 150 --fast --frames 20000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_two_view_loads PROPERTIES
  PASS_REGULAR_EXPRESSION "race: mode 1's pieces loaded \\(load 1\\)"
  FAIL_REGULAR_EXPRESSION "FATAL|unported|load 2"
)
add_test(NAME game_race_debug_m1_reloads
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race_debug_m1.txt --movie-offset 150 --fast --frames 20000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_debug_m1_reloads PROPERTIES
  PASS_REGULAR_EXPRESSION "race: mode 1's pieces loaded \\(load 2\\)"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# ending.txt (decomp b0c341a) with no offset: the last track's race, where the port's player
# takes item $80 (its picture $120 bytes, sent to $1380 and 16 words past $1400) at frame 26187.
# The race is the port's own (it diverges from the bench's: DECISIONS), so the hash is the
# port's: it pins the item's picture drawn instead of a stop.
add_test(NAME game_race_item_80_picture
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/ending.txt --fast --frames 26200 --shot 26190 -
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_item_80_picture PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 26190 picture hash 2e067c63c76e1cf0 brightness 11 drawn race"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# race_quit.txt (decomp 5d5c653): race1.txt, Start in the race, then L and R: the pause draws as
# any race picture (render_check.py 0 pixels off on the bench at 3 paused and 2 fading states),
# the race is left (port 8170 paused, 8300 back at the menu) with no stop.
add_test(NAME game_race_pause_quit
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race_quit.txt --movie-offset 150 --fast --frames 9000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_race_pause_quit PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# infra_race.txt (decomp port request U): the race after buying Infra-Red, with another car: the
# load unpacks its objects' tiles from $9C:A04F or $9C:9093 instead of $9D:9F2A (race_load, by
# $01E4); until 2026-11-30 the port stopped there (frame 9634). With no stop to 11000.
add_test(NAME game_infra_race_runs
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/infra_race.txt --movie-offset 150 --fast --frames 11000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_infra_race_runs PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# The race from boot, paused (race_quit.txt): every pixel drawn, the HUD's tile $157 included
# (what the game last wrote there: video_events.c; DECISIONS "The race HUD's left-over tile").
# Against the bench's paused picture (notes/race/probe/ppu_pause, local): the backdrop differs (the
# horizon accumulator counts NMIs: the console's longer load, DECISIONS "Race pacing"), so only
# the drawn count is pinned.
add_test(NAME game_picture_race_paused_from_boot
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/race_quit.txt --movie-offset 150 --fast --frames 8181 --compare 8180 notes/race/probe/ppu_pause/frame_08314.png
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_picture_race_paused_from_boot PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 8180 drawn race compared 57344 of 57344 pixels"
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
# The shop's engine list past level 3 (notes/movies/shop_engine_pw.txt, local: explore_pw.txt to
# its shop, then each engine item shown and bought; docs/DECISIONS.md "A census of the gate
# movies"): item 5 shown (port 10206 = bench frame_10359.png) and level 5 bought (port 10500 =
# frame_10652.png), 0 pixels each; lines with more than 32 sprites there. The other lists the same
# way (notes/movies/shop_{tires,gearbox,armor,boost}_pw.txt, local): each item shown and bought.
foreach(case "engine_item5;10206;10359;shop_engine_pw;engine/frame_10359"
             "engine_bought5;10500;10652;shop_engine_pw;engine/frame_10652"
             "tires_list;10560;10700;shop_tires_pw;lists/tires_10700"
             "gearbox_list;10560;10708;shop_gearbox_pw;lists/gearbox_10708"
             "armor_list;10560;10712;shop_armor_pw;lists/armor_10712"
             "boost_list;10560;10712;shop_boost_pw;lists/boost_10712")
  list(GET case 0 name)
  list(GET case 1 frame)
  list(GET case 2 picture)
  list(GET case 3 movie)
  list(GET case 4 ref)
  math(EXPR stop "${frame} + 1")
  add_test(NAME game_picture_shop_${name}
    COMMAND tg3000 --movie notes/movies/${movie}.txt --movie-offset 150 --fast --frames ${stop}
            --compare ${frame} notes/shop/${ref}.png
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_picture_shop_${name} PROPERTIES
    PASS_REGULAR_EXPRESSION "frame ${frame} drawn shop compared 57344 of 57344 pixels with the reference: 0 differ"
    FAIL_REGULAR_EXPRESSION "FATAL|unported"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# The star-name track census (notes/movies/stars, local: mkshop.sh's KRAZ prefix with each star
# name typed, then the bench's autopilot recorded; DECISIONS "The star-name track census"): the
# first track of each of the 12 systems races to about 6,300 frames past its shop with no stop.
foreach(star MERAK ZOSMAR SARIN ALDERAM KAJAM LESATH MIRAM SUBRAT TOYGETA VEGA5 NAOSPHEIN KRAZ)
  add_test(NAME game_star_race_${star}
    COMMAND tg3000 --movie notes/movies/stars/${star}.txt --movie-offset 150 --fast --frames 14600
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_star_race_${star} PROPERTIES
    FAIL_REGULAR_EXPRESSION "FATAL|unported"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# Every track (0..46, the game's three championship lists at $8A:CAC4/$CADE/$CB01): the memory
# before the race (notes/race/wram_before_race.bin) with the track words $0444/$047B set to it
# (notes/race/tracks_poke, local), X held from frame 100: 4,000 frames drawn with no stop
# (DECISIONS "The star-name track census").
foreach(t RANGE 0 46)
  if(t LESS 10)
    set(tt "0${t}")
  else()
    set(tt "${t}")
  endif()
  add_test(NAME game_track_race_${tt}
    COMMAND tg3000 --wram notes/race/tracks_poke/wram_track${tt}.bin --screen race --fast --frames 4000
            --movie notes/race/tracks_poke/hold_x.txt
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  )
  set_tests_properties(game_track_race_${tt} PROPERTIES
    FAIL_REGULAR_EXPRESSION "FATAL|unported"
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
    SKIP_RETURN_CODE 77
  )
endforeach()
# explore_pw.txt run plainly (offset 150): the port leaves the bench's path in the shop and races
# on the password's later track with markers set (DECISIONS "A census of the gate movies"): no stop.
add_test(NAME game_explore_pw_runs
  COMMAND tg3000 --movie extern/tg3000-decomp/tools/bench/movies/explore_pw.txt --movie-offset 150 --fast --frames 29000
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
set_tests_properties(game_explore_pw_runs PROPERTIES
  FAIL_REGULAR_EXPRESSION "FATAL|unported"
)
set_tests_properties(game_picture_ticker_after_race game_race1_runs_title_demos game_explore_pw_runs game_autopilot_runs_mode1_demo game_race_pause_quit game_infra_race_runs game_picture_race_paused_from_boot
  game_autopilot_runs_vs_demo game_race_two_view_loads game_race_debug_m1_reloads game_race_item_80_picture game_picture_champ_after_race game_picture_ticker_after_race2 PROPERTIES
  ENVIRONMENT "SDL_VIDEODRIVER=dummy;TG3000_HEADLESS=1"
  SKIP_RETURN_CODE 77
)
