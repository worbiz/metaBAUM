cmake_minimum_required(VERSION 3.16)
project(metaBAUM C)

set(CMAKE_C_STANDARD 11)

# Pfade setzen
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/metaBAUM)

# Bibliotheken finden (System vorausgesetzt)
find_package(SQLite3 REQUIRED)

# Exiv2 optional prüfen - falls verfügbar echte EXIF-Extraktion, sonst Stub
find_package(Exiv2 EXIV2_VERSION 28.9.0 OPTIONAL)

# FFmpeg optional prüfen - falls verfügbar Video/Audio-Metadaten, sonst Stub
find_package(FFmpeg)

# Definierungen für bedingte Kompilierung in metadata.c
if(EXIV2_FOUND)
    add_definitions(-DENABLE_EXIV2)
    message(STATUS "exiv2 found - enabling real EXIF extraction")
else()
    message(STATUS "exiv2 not found - using Stub implementation for metadata")
endif()

if(FFMPEG_FOUND)
    add_definitions(-DENABLE_FFMPEG)
    message(STATUS "ffmpeg found - enabling real video/audio metadata")
else()
    message(STATUS "ffmpeg not found - using Stub implementation for multimedia")
endif()

# Quelldateien sammeln
aux_source_directory(src SRC_FILES)

# Executable erstellen
add_executable(metaBAUM src/main.c src/metadata.c src/vault.c src/utils.c)

# Bibliotheken verknüpfen (nur wenn Bibliotheken gefunden)
if(EXIV2_FOUND)
    target_link_libraries(metaBAUM PRIVATE SQLite3::SQLite3 Exiv2::Exiv2)
endif()

if(FFMPEG_FOUND)
    target_link_libraries(metaBAUM PRIVATE avcodec avformat)
endif()

# Release-Optimierung
set(CMAKE_BUILD_TYPE Release)
set(CMAKE_C_FLAGS_RELEASE "-O2 -s -std=c11 -Wall -Wextra")