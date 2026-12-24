# miniaudio plays the sound and reads WAV and MP3 files on the platforms without Win32.
# The game uses it only behind two interfaces: Core/GameEngineDevice/Include/AudioDevice/DeviceAudioManager.h and
# Core/GameEngineDevice/Include/StdDevice/Common/AudioFileReader.h.

FetchContent_Declare(
    miniaudio
    URL                  https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/miniaudio.h
    URL_HASH             SHA256=6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e
    DOWNLOAD_NO_EXTRACT  TRUE
)

FetchContent_MakeAvailable(miniaudio)

# The library is a single header, so one source file of our own holds its code.
file(CONFIGURE
    OUTPUT  ${CMAKE_CURRENT_BINARY_DIR}/miniaudio/miniaudio.c
    CONTENT "#define MINIAUDIO_IMPLEMENTATION\n#include \"miniaudio.h\"\n"
)

add_library(miniaudio STATIC ${CMAKE_CURRENT_BINARY_DIR}/miniaudio/miniaudio.c)
target_include_directories(miniaudio SYSTEM PUBLIC ${miniaudio_SOURCE_DIR})

# Build only the parts that the game uses. The definitions must be the same for the library and its users.
target_compile_definitions(miniaudio PUBLIC
    MA_NO_ENCODING
    MA_NO_FLAC
    MA_NO_GENERATION
    MA_NO_RESOURCE_MANAGER
)
# On Linux and macOS it loads the sound libraries of the system when the game starts.
if(NOT APPLE)
    find_package(Threads REQUIRED)
    target_link_libraries(miniaudio PUBLIC m Threads::Threads ${CMAKE_DL_LIBS})
endif()
