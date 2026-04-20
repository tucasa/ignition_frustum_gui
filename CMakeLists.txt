cmake_minimum_required(VERSION 3.16)
cmake_policy(SET CMP0100 NEW)
project(ignition_frustum_gui VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

include(CTest)

set(FRUSTUM_GUI_PLUGIN_OUTPUT_DIR ${CMAKE_BINARY_DIR}/gui_plugins)
set(FRUSTUM_GUI_AUX_OUTPUT_DIR ${CMAKE_BINARY_DIR}/aux)

find_package(ignition-cmake2 REQUIRED)
find_package(ignition-gazebo6 REQUIRED COMPONENTS gui rendering)
find_package(ignition-gui6 REQUIRED)
find_package(ignition-rendering6 REQUIRED)
find_package(ignition-plugin1 REQUIRED COMPONENTS register)
find_package(ignition-common4 REQUIRED)
find_package(ignition-math6 REQUIRED)
find_package(ignition-utils1 REQUIRED)
find_package(Qt5 REQUIRED COMPONENTS Core)

add_library(frustum_geometry STATIC
  include/frustum_gui_plugin/FrustumGeometry.hh
  src/FrustumGeometry.cc
)
set_target_properties(frustum_geometry PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  ARCHIVE_OUTPUT_DIRECTORY ${FRUSTUM_GUI_AUX_OUTPUT_DIR}
)
target_include_directories(frustum_geometry
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(frustum_geometry
  PUBLIC
    ignition-math6::ignition-math6
)

qt5_wrap_cpp(FRUSTUM_GUI_PLUGIN_MOCS
  include/frustum_gui_plugin/FrustumGuiPlugin.hh
)

add_library(FrustumGuiPlugin SHARED
  include/frustum_gui_plugin/FrustumGuiPlugin.hh
  src/FrustumGuiPlugin.cc
  qml/Camera_FOVFrustum.qrc
  ${FRUSTUM_GUI_PLUGIN_MOCS}
)
target_include_directories(FrustumGuiPlugin
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  PRIVATE
    /usr/include/ignition/cmake2
)
target_link_libraries(FrustumGuiPlugin
  PRIVATE
    frustum_geometry
    ignition-gazebo6::gui
    ignition-gazebo6::rendering
    ignition-gui6::ignition-gui6
    ignition-rendering6::ignition-rendering6
    ignition-plugin1::ignition-plugin1
    ignition-plugin1::register
    ignition-common4::ignition-common4
    ignition-math6::ignition-math6
    ignition-utils1::ignition-utils1
)
set_target_properties(FrustumGuiPlugin PROPERTIES
  OUTPUT_NAME Camera_FOVFrustum
  LIBRARY_OUTPUT_DIRECTORY ${FRUSTUM_GUI_PLUGIN_OUTPUT_DIR}
)

install(TARGETS FrustumGuiPlugin
  LIBRARY DESTINATION lib
)
install(FILES plugin.xml
  DESTINATION share/${PROJECT_NAME}
)

if(BUILD_TESTING)
  add_executable(frustum_geometry_test
    tests/FrustumGeometry_TEST.cc
  )
  target_link_libraries(frustum_geometry_test
    PRIVATE
      frustum_geometry
      ignition-math6::ignition-math6
  )
  set_target_properties(frustum_geometry_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${FRUSTUM_GUI_AUX_OUTPUT_DIR}
  )
  add_test(NAME frustum_geometry_test COMMAND frustum_geometry_test)
endif()
