cmake_minimum_required(VERSION 3.16)
project(LecteurVideo CXX)

# Spécifier le standard C++ (C++17 est recommandé/requis pour Qt6)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Debug)

# Activer la gestion automatique de Qt (MOC, UIC, RCC)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# 1. Trouver Qt (le module Widgets inclut les boutons, fenêtres, etc.)
find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

# Utiliser pkg-config pour trouver les librairies système (VLC et FFmpeg)
find_package(PkgConfig REQUIRED)

# 2. Trouver libVLC
pkg_check_modules(VLC REQUIRED libvlc)

# 3. Trouver FFmpeg (j'inclus les modules de base, ajoute ceux dont tu as besoin)
pkg_check_modules(FFMPEG REQUIRED libavcodec libavformat libavutil libswscale libswresample)

# Définir l'exécutable et tes fichiers source
add_executable(MonLecteur
    main.cpp
    MediaPlayer.cpp
    DemuxThread.cpp
    VideoDecodeThread.cpp
    AudioDecodeThread.cpp
    CustomQAudioDevice.cpp
    MasterClock.cpp
)

# Ajouter les chemins d'en-tête (headers) pour VLC et FFmpeg
target_include_directories(MonLecteur PRIVATE
    ${VLC_INCLUDE_DIRS}
    ${FFMPEG_INCLUDE_DIRS}
)

# Lier les dossiers contenant les fichiers .so (au cas où ils ne sont pas standards)
target_link_directories(MonLecteur PRIVATE
    ${VLC_LIBRARY_DIRS}
    ${FFMPEG_LIBRARY_DIRS}
)

# Lier toutes les bibliothèques à ton exécutable
target_link_libraries(MonLecteur PRIVATE
    Qt6::Widgets 
    Qt6::Multimedia
    ${VLC_LIBRARIES}
    ${FFMPEG_LIBRARIES}
)