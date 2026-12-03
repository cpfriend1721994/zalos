set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_AR aarch64-linux-gnu-ar CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB aarch64-linux-gnu-ranlib CACHE FILEPATH "" FORCE)
set(CMAKE_STRIP aarch64-linux-gnu-strip CACHE FILEPATH "" FORCE)
set(PKG_CONFIG_EXECUTABLE /usr/local/bin/aarch64-linux-gnu-pkg-config CACHE FILEPATH "")

if(DEFINED ENV{QT_HOST_PATH} AND NOT "$ENV{QT_HOST_PATH}" STREQUAL "")
    set(QT_HOST_PATH "$ENV{QT_HOST_PATH}" CACHE PATH "")
else()
    set(QT_HOST_PATH "/opt/qt6-host" CACHE PATH "")
endif()
set(QT_HOST_PATH_CMAKE_DIR "${QT_HOST_PATH}/lib/cmake" CACHE PATH "")

set(CMAKE_PREFIX_PATH "/opt/qt6" CACHE PATH "")
set(CMAKE_FIND_ROOT_PATH
    /opt/qt6
    /opt/jxl-deps
    /opt/jxl
    /usr/aarch64-linux-gnu
    /usr/lib/aarch64-linux-gnu
    /usr/include/aarch64-linux-gnu
    /usr/include
)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(ENV{PKG_CONFIG_LIBDIR} "/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-Wl,-rpath-link,/opt/qt6/lib:/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-Wl,-rpath-link,/opt/qt6/lib:/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu")
