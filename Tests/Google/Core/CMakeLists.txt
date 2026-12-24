# Tests of the base libraries, which do not need a game.
set(CORE_LIBRARIES_GOOGLETEST_SRC
    Libraries/Compression/CompressionManagerTest.cpp
    Libraries/WWVegas/WWLib/chunkio_test.cpp
    Libraries/WWVegas/WWLib/crc_test.cpp
    Libraries/WWVegas/WWLib/mempool_test.cpp
    Libraries/WWVegas/WWLib/targa_test.cpp
    Libraries/WWVegas/WWLib/thread_test.cpp
    Libraries/WWVegas/WWLib/widestring_test.cpp
    Libraries/WWVegas/WWMath/WWMathCalls.h
    Libraries/WWVegas/WWMath/WWMathDumps.h
    Libraries/WWVegas/WWMath/WWMathKeys.h
    Libraries/WWVegas/WWMath/WWMathTest.cpp
    Libraries/WWVegas/WWMath/WWMathTestCase.h
)

# Core GameEngine code needs a game to compile, so g_googletest and z_googletest compile these sources.
set(COREI_GOOGLETEST_SRC
    ${CORE_LIBRARIES_GOOGLETEST_SRC}
    GoogleTestMain.cpp
    GameEngine/Common/AsciiStringTest.cpp
    GameEngine/Common/FileSystemTest.cpp
    GameEngine/Common/FileSystemTestFixture.h
    GameEngine/Common/INITest.cpp
    GameEngine/Common/PartitionSolverTest.cpp
    GameEngine/Common/VeterancyLevelFlagsTest.cpp
    GameEngine/GameClient/DisplayStringDummyTest.cpp
    GameEngine/GameLogic/PathfindTieBreakingTest.cpp
    GameEngine/GameNetwork/NetPacketTest.cpp
    GameEngine/GameNetwork/UDPTest.cpp
    GameEngineDevice/StdDevice/Common/StdLocalFileSystemTest.cpp
    Libraries/WWVegas/WW3D2/GammaRampTest.cpp
    Libraries/WWVegas/WW3D2/TextureAtlasTest.cpp
    Libraries/WWVegas/WW3D2/hlod_test.cpp
)

# Needs WWAudio, which has only a Windows version.
if(WIN32)
    list(APPEND COREI_GOOGLETEST_SRC
        Libraries/WWVegas/WW3D2/soundrobj_test.cpp
    )
endif()

# The window, the input devices, the graphics and the fonts of the platforms without Win32.
if(NOT WIN32)
    list(APPEND COREI_GOOGLETEST_SRC
        GameEngine/GameClient/AppWindowTest.cpp
        GameEngine/GameClient/CursorFileTest.cpp
        GameEngineDevice/MiniaudioDevice/MiniaudioManagerTest.cpp
        GameEngineDevice/StdDevice/Common/AudioFileReaderTest.cpp
        GameEngineDevice/StdDevice/Common/ToneFiles.h
        GameEngineDevice/StdDevice/Common/WavFile.h
        GameEngineDevice/StdDevice/GameClient/StdInputTest.cpp
        GameEngineDevice/VideoDevice/AviFile.h
        GameEngineDevice/VideoDevice/FFmpegVideoPlayerTest.cpp
        GameEngineDevice/W3DDevice/GameClient/TerrainTexTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DProjectedShadowTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DScreenFiltersTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DScreenshotTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DSmudgeTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DSnowTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DTreeShaderTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DVolumetricShadowTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DWaterTest.cpp
        GameEngineDevice/W3DDevice/GameClient/W3DFixedFunctionShadersTest.cpp
        Libraries/WWVegas/WW3D2/GPUDeviceTest.cpp
        Libraries/WWVegas/WW3D2/GlyphRasterizerTest.cpp
        Libraries/WWVegas/WW3D2/RendererTest.cpp
        Libraries/WWVegas/WW3D2/RenderTargetTest.cpp
        Libraries/WWVegas/WW3D2/RendererTestFixture.h
    )
endif()

# On other platforms than Windows, the base libraries also build without a game, so their tests have a program of their own.
if(NOT WIN32)
    add_executable(core_googletest ${CORE_LIBRARIES_GOOGLETEST_SRC})
    target_link_libraries(core_googletest PRIVATE
        core_wwcommon
        corei_always
        core_compression
        core_wwmath
        core_wwlib
        core_wwdebug
        core_wwlib # wwdebug and wwlib need each other.
        core_wwstub
        depsi_googletest
        GTest::gtest_main
    )
    add_test(NAME core_googletest COMMAND core_googletest)
endif()

add_library(corei_googletest INTERFACE)

target_sources(corei_googletest INTERFACE ${COREI_GOOGLETEST_SRC})

target_link_libraries(corei_googletest INTERFACE
    depsi_googletest
    GTest::gtest
)

if(WIN32)
    target_link_libraries(corei_googletest INTERFACE
        comctl32
        imm32
        vfw32
        winmm
    )
endif()

if(NOT WIN32)
    # The test of the window sends SDL events, and the one of the screenshots reads the files with stb_image.
    target_link_libraries(corei_googletest INTERFACE
        SDL3::SDL3
        stb
    )
endif()
