set(WWDOWNLOAD_SRC
    Download.h
    DownloadDebug.h
    downloaddefs.h
    ftp.h
    ftpdefs.h
    registry.cpp
    Registry.h
    urlBuilder.cpp
    urlBuilder.h
)

if(WIN32)
    list(APPEND WWDOWNLOAD_SRC
        Download.cpp
        FTP.cpp
    )
else()
    list(APPEND WWDOWNLOAD_SRC
        DownloadUnavailable.cpp
    )
endif()

add_library(corei_wwdownload INTERFACE)

target_sources(corei_wwdownload INTERFACE ${WWDOWNLOAD_SRC})

target_link_libraries(corei_wwdownload INTERFACE
    core_wwcommon
    $<$<BOOL:${WIN32}>:ws2_32>
)
