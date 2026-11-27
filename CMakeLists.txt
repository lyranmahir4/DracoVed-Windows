cmake_minimum_required(VERSION 3.21)
project(DracoVed VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

# ---------------------------------------------------------------------------
# Swiss Ephemeris (AGPL / commercial dual licence - fine for personal use).
# We use the built-in Moshier ephemeris, so no data files are required.
# ---------------------------------------------------------------------------
set(SWE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/swisseph)
add_library(swisseph STATIC
    ${SWE_DIR}/swecl.c
    ${SWE_DIR}/swedate.c
    ${SWE_DIR}/swehel.c
    ${SWE_DIR}/swehouse.c
    ${SWE_DIR}/swejpl.c
    ${SWE_DIR}/swemmoon.c
    ${SWE_DIR}/swemplan.c
    ${SWE_DIR}/sweph.c
    ${SWE_DIR}/swephlib.c
)
target_include_directories(swisseph PUBLIC ${SWE_DIR})
if(MSVC)
    target_compile_options(swisseph PRIVATE /w)
else()
    target_compile_options(swisseph PRIVATE -w)
endif()

# ---------------------------------------------------------------------------
# Howard Hinnant's date/tz with the IANA tz database (historical UTC offsets).
# tz.cpp's file list lacks "backzone", which holds the pre-1970 history of zones
# IANA has merged into links (e.g. Europe/Oslo -> Europe/Berlin). We compile a
# copy with backzone added rather than modifying the vendored source.
# ---------------------------------------------------------------------------
set(DATE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/date)
set(TZDATA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tzdata)
file(READ ${DATE_DIR}/src/tz.cpp TZ_SRC)
string(REPLACE "\"backward\", \"etcetera\"" "\"backward\", \"backzone\", \"etcetera\"" TZ_SRC_PATCHED "${TZ_SRC}")
if(TZ_SRC_PATCHED STREQUAL TZ_SRC)
    message(FATAL_ERROR "Could not add backzone to date/src/tz.cpp file list - upstream changed?")
endif()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/date_tz.cpp.in "${TZ_SRC_PATCHED}")
configure_file(${CMAKE_CURRENT_BINARY_DIR}/date_tz.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/date_tz.cpp COPYONLY)
add_library(datetz STATIC ${CMAKE_CURRENT_BINARY_DIR}/date_tz.cpp)
target_include_directories(datetz PUBLIC ${DATE_DIR}/include)
target_compile_definitions(datetz PUBLIC USE_OS_TZDB=0 HAS_REMOTE_API=0 AUTO_DOWNLOAD=0 HAS_TM_ZONE=0)
if(WIN32)
    target_link_libraries(datetz PUBLIC ole32 shell32)
endif()

# ---------------------------------------------------------------------------
add_executable(DracoVed WIN32
    src/main.cpp
    src/astro/Ephemeris.h      src/astro/Ephemeris.cpp
    src/astro/Aspects.h        src/astro/Aspects.cpp
    src/astro/Vedic.h          src/astro/Vedic.cpp
    src/astro/Format.h         src/astro/Format.cpp
    src/data/Profile.h         src/data/Profile.cpp
    src/geo/Geocoder.h         src/geo/Geocoder.cpp
    src/geo/TimeZoneDb.h       src/geo/TimeZoneDb.cpp
    src/ui/MainWindow.h        src/ui/MainWindow.cpp
    src/ui/WheelWidget.h       src/ui/WheelWidget.cpp
    src/ui/IndianChartWidget.h src/ui/IndianChartWidget.cpp
    src/ui/ChartDataDialog.h   src/ui/ChartDataDialog.cpp
    src/ui/Theme.h             src/ui/Theme.cpp
    src/ui/HoverCard.h         src/ui/HoverCard.cpp
    src/ui/DashaTimeline.h     src/ui/DashaTimeline.cpp
    src/ui/DateFormat.h        src/ui/DateFormat.cpp
    src/astro/Events.h         src/astro/Events.cpp
    src/astro/Returns.h        src/astro/Returns.cpp
    src/astro/Gochara.h        src/astro/Gochara.cpp
    src/astro/Progressions.h   src/astro/Progressions.cpp
    src/astro/Lunations.h      src/astro/Lunations.cpp
    src/astro/PlanetaryHours.h src/astro/PlanetaryHours.cpp
    src/astro/Firdaria.h       src/astro/Firdaria.cpp
    src/ui/GocharaGraph.h      src/ui/GocharaGraph.cpp
)
target_include_directories(DracoVed PRIVATE src)
target_link_libraries(DracoVed PRIVATE Qt6::Widgets Qt6::Network swisseph datetz)

# Ship the tz database next to the executable.
set(TZ_FILES africa antarctica asia australasia backward backzone etcetera europe
             northamerica southamerica leapseconds version windowsZones.xml)
foreach(f ${TZ_FILES})
    list(APPEND TZ_PATHS ${TZDATA_DIR}/${f})
endforeach()
add_custom_command(TARGET DracoVed POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:DracoVed>/tzdata
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${TZ_PATHS} $<TARGET_FILE_DIR:DracoVed>/tzdata
    COMMENT "Copying IANA tz database")
