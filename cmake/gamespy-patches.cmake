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

# TheSuperHackers @bugfix The first entry of the buddy and block lists is copied with a loop bounded by
# sizeof(buffer), so an entry of 512 or more characters writes the terminating zero one byte past the
# 512-byte stack buffer. Stop the loop one byte earlier, as gpiValueForKeyWithIndex does for the other entries.
set(GAMESPY_LIST_LOOP_OLD "for (j = 0; (j < sizeof(buffer)) && ((c = str[j]) != '\\0') && (c != ','); j++) {")
set(GAMESPY_LIST_LOOP_NEW "for (j = 0; (j < (sizeof(buffer) - 1)) && ((c = str[j]) != '\\0') && (c != ','); j++) {")
gamespy_replace_once("src/gp/gpibuddy.c" "${GAMESPY_LIST_LOOP_OLD}" "${GAMESPY_LIST_LOOP_NEW}")
gamespy_replace_once("src/gp/gpiprofile.c" "${GAMESPY_LIST_LOOP_OLD}" "${GAMESPY_LIST_LOOP_NEW}")
