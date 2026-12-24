# Retail game compatibility options

set(RTS_BUILD_OPTION_RETAIL_COMPATIBLE_GAME "DEFAULT" CACHE STRING "Build for retail game compatibility. OFF enables retail-incompatible fixes. DEFAULT follows GameDefines.h on Windows and is OFF on other platforms.")
set_property(CACHE RTS_BUILD_OPTION_RETAIL_COMPATIBLE_GAME PROPERTY STRINGS DEFAULT ON OFF)

# The original game never ran on other platforms, and programs for them can't calculate like it does. Without retail
# compatibility the game uses deterministic math, which gives the same results on all platforms.
set(_retail_option "${RTS_BUILD_OPTION_RETAIL_COMPATIBLE_GAME}")
if(NOT WIN32 AND _retail_option STREQUAL "DEFAULT")
    set(_retail_option "OFF")
endif()

collect_defines_from_file(_retail_guards "${CMAKE_CURRENT_SOURCE_DIR}/Core/GameEngine/Include/Common/GameDefines.h" "RETAIL_COMPATIBLE_")
collect_defines_from_file(_retail_base_guards "${CMAKE_CURRENT_SOURCE_DIR}/Core/Libraries/Source/Lib/Include/Lib/BaseDefines.h" "RETAIL_COMPATIBLE_")
list(APPEND _retail_guards ${_retail_base_guards})
list(REMOVE_DUPLICATES _retail_guards)
define_tristate_option(_retail_option RetailCompatibleGame "Build with Retail Compatibility" "${_retail_guards}" "")
unset(_retail_guards)
unset(_retail_base_guards)

if(NOT CMAKE_CXX_COMPILER_VERSION VERSION_EQUAL "12.0.8804" AND NOT _retail_option STREQUAL "OFF")
    message(NOTICE "")
    message(NOTICE "  Retail compatibility: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} is not CRC-compatible with retail.")
    message(NOTICE "  Retail builds need the VC6 SP6 compiler (12.00.8804).")
    message(NOTICE "")
endif()
unset(_retail_option)
