cmake_minimum_required(VERSION 3.16)

project(OpenSpeedy VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 启用Qt静态链接
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network LinguistTools)
if(WIN32)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS WinExtras)
endif()
set(TS_FILES OpenSpeedy_zh_CN.ts)

set(PROJECT_SOURCES
        main.cpp
        mainwindow.cpp
        mainwindow.h
        mainwindow.ui
        ${TS_FILES}
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    if(WIN32)
        qt_add_executable(OpenSpeedy
            MANUAL_FINALIZATION
            ${PROJECT_SOURCES}
            winutils.h winutils.cpp
            processmonitor.h processmonitor.cpp
            resources.qrc
            images/icon.ico images/logo.png
            icons.rc
        )
    else()
        qt_add_executable(OpenSpeedy
            MANUAL_FINALIZATION
            ${PROJECT_SOURCES}
            sysutils.h sysutils_linux.cpp
            processmonitor.h processmonitor.cpp
            resources.qrc
            images/logo.png
        )
    endif()

# Define target properties for Android with Qt 6 as:
#    set_property(TARGET OpenSpeedy APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    if(ANDROID)
        add_library(OpenSpeedy SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
      qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
      
      if(WIN32)
          add_definitions("-DUNICODE -DNOMINMAX")
          add_executable(OpenSpeedy
              ${PROJECT_SOURCES}
              ${QM_FILES}
              processmonitor.h processmonitor.cpp
              resources.qrc
              images/icon.ico images/logo.png
              icons.rc
              config.h
              windbg.h
              docs/README_en.md
              docs/README_ja.md
              aboutdialog.ui
              aboutdialog.h aboutdialog.cpp aboutdialog.ui
              preferencedialog.h preferencedialog.cpp preferencedialog.ui
              qsinglekeysequenceedit.h qsinglekeysequenceedit.cpp
          )

          add_library(sysutils
            sysutils.h sysutils_win.cpp
            cpuutils.h cpuutils.cpp
            memutils.h memutils.cpp
          )

          target_include_directories(sysutils PUBLIC
              ${CMAKE_CURRENT_SOURCE_DIR}
          )

        target_link_libraries(sysutils PUBLIC Qt${QT_VERSION_MAJOR}::Core pdh)
      else()
          # Linux Build
          add_executable(OpenSpeedy
              ${PROJECT_SOURCES}
              ${QM_FILES}
              processmonitor.h processmonitor.cpp
              resources.qrc
              images/logo.png
              config.h
              docs/README_en.md
              docs/README_ja.md
              aboutdialog.ui
              aboutdialog.h aboutdialog.cpp aboutdialog.ui
              preferencedialog.h preferencedialog.cpp preferencedialog.ui
              qsinglekeysequenceedit.h qsinglekeysequenceedit.cpp
          )
          
          add_library(sysutils
            sysutils.h sysutils_linux.cpp
            cpuutils.h cpuutils.cpp
            memutils.h memutils.cpp
          )
          
          target_include_directories(sysutils PUBLIC
              ${CMAKE_CURRENT_SOURCE_DIR}
          )
          
          target_link_libraries(sysutils PUBLIC Qt${QT_VERSION_MAJOR}::Core)
      endif()
    endif()

    #qt6_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()



target_link_libraries(OpenSpeedy PRIVATE
  Qt${QT_VERSION_MAJOR}::Widgets
  Qt${QT_VERSION_MAJOR}::Network
)

if(WIN32)
    target_link_libraries(OpenSpeedy PRIVATE
      Qt${QT_VERSION_MAJOR}::WinExtras
      sysutils
    )
else()
    target_link_libraries(OpenSpeedy PRIVATE
      sysutils
    )
endif()

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.OpenSpeedy)
endif()

if(WIN32)
    set_target_properties(OpenSpeedy PROPERTIES
        ${BUNDLE_ID_OPTION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        MACOSX_BUNDLE TRUE
        WIN32_EXECUTABLE TRUE
        LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\" /SUBSYSTEM:WINDOWS"
    )
else()
    set_target_properties(OpenSpeedy PROPERTIES
        ${BUNDLE_ID_OPTION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    )
endif()

include(GNUInstallDirs)
install(TARGETS OpenSpeedy
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(OpenSpeedy)
endif()

if(WIN32)
    add_subdirectory(third_party/minhook)
    add_subdirectory(bridge)
endif()

add_subdirectory(speedpatch)

