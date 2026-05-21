cmake_minimum_required(VERSION 3.20)
project(Keylogger)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Definiciones para compatibilidad con Windows 7+ y optimización
add_definitions(-D_WIN32_WINNT=0x0601)
add_definitions(-DWIN32_LEAN_AND_MEAN)

# --- RUTA DE OPENCV ESTÁTICO ---
set(OPENCV_INSTALL_DIR "/home/jhuniorm/Proyecto_trabajo/labC/opencv_static/install")

include_directories(include)
include_directories("${OPENCV_INSTALL_DIR}/include")
link_directories("${OPENCV_INSTALL_DIR}/x64/mingw/staticlib")

set(SOURCE_FILES src/main.cpp src/KeyHook.cpp src/Mailer.cpp src/Utils.cpp src/Screen.cpp src/Camera.cpp src/Crypto.cpp src/Clipboard.cpp src/Audio.cpp)
set(HEADER_FILES include/Config.h include/KeyHook.h include/Mailer.h include/Utils.h include/Screen.h include/Camera.h include/Crypto.h include/Clipboard.h include/Audio.h)

add_executable(Keylogger WIN32 ${SOURCE_FILES} ${HEADER_FILES})

# Enlazado estático total
target_link_options(Keylogger PRIVATE -static -static-libgcc -static-libstdc++)

target_link_libraries(Keylogger
        # 1. Módulos de OpenCV (Nombres exactos según tu dir)
        opencv_highgui4140
        opencv_videoio4140
        opencv_imgcodecs4140
        opencv_imgproc4140
        opencv_core4140

        # 2. Dependencias de Terceros (AJUSTADOS A TU SISTEMA)
        # Nota: Si el archivo es liblibpng.a, el linker necesita "libpng"
        libjpeg-turbo
        libpng
        libtiff
        libwebp
        libopenjp2
        IlmImf        # Este es libIlmImf.a, por eso solo va IlmImf
        zlib          # Este es libzlib.a, por eso solo va zlib
        ade           # Este es libade.a, por eso solo va ade
        libprotobuf   # Este es liblibprotobuf.a

        # 3. Librerías del sistema Windows esenciales
        ws2_32 wininet urlmon gdiplus gdi32 user32 advapi32 shell32
        shlwapi ole32 oleaut32 uuid bcrypt comctl32 vfw32 windowscodecs winmm
)