# Applies source fixes to the fetched GameSpy SDK until they are part of the pinned SDK commit.
# Run as the FetchContent PATCH_COMMAND with the SDK source folder as the working directory.
# Each fix replaces one exact line and is skipped when the fixed line is already there,
# so running this again on an already patched source changes nothing.

function(gamespy_replace_once file old new)
    file(READ "${file}" content)
    string(FIND "${content}" "${new}" new_pos)
    if(NOT new_pos EQUAL -1)
        return()
    endif()
    string(FIND "${content}" "${old}" old_pos)
    string(FIND "${content}" "${old}" old_pos_last REVERSE)
    if(old_pos EQUAL -1 OR NOT old_pos EQUAL old_pos_last)
        message(FATAL_ERROR "GameSpy SDK patch does not apply to ${file}. Update cmake/gamespy-patches.cmake for the new SDK commit.")
    endif()
    string(REPLACE "${old}" "${new}" content "${content}")
    file(WRITE "${file}" "${content}")
endfunction()

# TheSuperHackers @bugfix A split server browser reply copies each player and team key name into the
# 128-byte stack buffer tempkey with sprintf, so a host that sends a longer key name writes past the buffer.
# Reject key names over 100 bytes, as SBServerParseQR2FullKeysSingle already does for the same buffer.
set(GAMESPY_SPLIT_TEMPKEY_OLD "                char tempkey[128];\n")
set(GAMESPY_SPLIT_TEMPKEY_NEW "                char tempkey[128];\n\n                if (dlen > 100) //key is too long, may cause buffer overrun\n                    return;\n")
gamespy_replace_once("src/serverbrowsing/sb_server.c" "${GAMESPY_SPLIT_TEMPKEY_OLD}" "${GAMESPY_SPLIT_TEMPKEY_NEW}")
