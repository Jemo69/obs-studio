cmake_minimum_required(VERSION 3.24)
project(obs-vmix-switcher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

set(VMIX_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_executable(obs-vmix-switcher
  main.cpp
  MonitorRenderer.cpp
  InputCardWidget.cpp
  VmixMainWindow.cpp
  SwitcherTypes.hpp
  SwitcherTheme.hpp
  MonitorRenderer.hpp
  InputCardWidget.hpp
  VmixMainWindow.hpp
  "${VMIX_CORE_DIR}/OverlayEngine.cpp"
  "${VMIX_CORE_DIR}/StingerBank.cpp"
  "${VMIX_CORE_DIR}/AudioBusMatrix.cpp"
  "${VMIX_CORE_DIR}/TriggerEngine.cpp"
  "${VMIX_CORE_DIR}/VmixApiRouter.cpp"
  "${VMIX_CORE_DIR}/DataSourceBinder.cpp"
  "${VMIX_CORE_DIR}/ReplayController.cpp"
  "${VMIX_CORE_DIR}/PtzController.cpp"
  "${VMIX_CORE_DIR}/MultiCorderController.cpp"
  "${VMIX_CORE_DIR}/MixInputManager.cpp"
  "${VMIX_CORE_DIR}/ShortcutManager.cpp"
)

target_include_directories(obs-vmix-switcher PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${VMIX_CORE_DIR}"
)

target_link_libraries(obs-vmix-switcher PRIVATE
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Network
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(obs-vmix-switcher PRIVATE -Wall -Wextra -Wpedantic)
endif()
