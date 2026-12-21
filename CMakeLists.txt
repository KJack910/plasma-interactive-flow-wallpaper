cmake_minimum_required(VERSION 3.22)
project(xmb-native-plasma VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Quick Qml OpenGL DBus)

set(PACKAGE_DIR "${CMAKE_SOURCE_DIR}/package")
set(PLUGIN_DIR "${PACKAGE_DIR}/contents/ui/xmbnative")

add_library(xmbnativeplugin SHARED
    src/xmbnativeplugin.cpp
    src/xmbnativeplugin.h
    src/xmbrendereritem.cpp
    src/xmbrendereritem.h
    src/particlemotion.cpp
    src/entropy.cpp
    src/entropy.h
    src/entropytypes.h
    src/entropyoptions.h
    src/settingsfile.cpp
    src/settingsfile.h
    src/systemusageitem.cpp
    src/systemusageitem.h
    src/outputvisibilitycontroller.cpp
    src/outputvisibilitycontroller.h
)

target_link_libraries(xmbnativeplugin PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Qml
    Qt6::OpenGL
    Qt6::DBus
)

target_include_directories(xmbnativeplugin PRIVATE "${CMAKE_SOURCE_DIR}/src")

enable_testing()
find_program(XMB_QML6 qml6)
find_program(XMB_XVFB xvfb-run)
find_program(XMB_DBUS_SESSION dbus-run-session)
if(XMB_QML6 AND XMB_XVFB AND XMB_DBUS_SESSION)
    add_test(NAME xmb_entropy_controls COMMAND ${XMB_DBUS_SESSION} -- ${XMB_XVFB} -a bash tests/entropy-controls.sh)
    set_tests_properties(xmb_entropy_controls PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        TIMEOUT 25 ENVIRONMENT "QT_QPA_PLATFORM=xcb;QSG_RHI_BACKEND=opengl;XMB_PRIVATE_BUS=1")
endif()
find_program(NODE_EXECUTABLE node)
find_package(Python3 COMPONENTS Interpreter QUIET)
add_executable(xmb_zoomboundaries_test tests/zoom-boundaries.cpp)
target_link_libraries(xmb_zoomboundaries_test PRIVATE Qt6::Core)
target_include_directories(xmb_zoomboundaries_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_zoomboundaries COMMAND xmb_zoomboundaries_test)

add_executable(xmb_meshvisibility_test tests/mesh-visibility.cpp)
target_include_directories(xmb_meshvisibility_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_meshvisibility COMMAND xmb_meshvisibility_test)

add_executable(xmb_meshgeometry_test tests/mesh-geometry.cpp)
target_include_directories(xmb_meshgeometry_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_meshgeometry COMMAND xmb_meshgeometry_test)

add_executable(xmb_particlegeometry_test tests/particle-geometry.cpp)
target_link_libraries(xmb_particlegeometry_test PRIVATE Qt6::Core)
target_include_directories(xmb_particlegeometry_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_particlegeometry COMMAND xmb_particlegeometry_test)

add_executable(xmb_entropy_test tests/entropy.cpp src/entropy.cpp)
target_include_directories(xmb_entropy_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_entropy COMMAND xmb_entropy_test)

add_executable(xmb_particlemotion_test tests/particle-motion.cpp src/particlemotion.cpp src/entropy.cpp)
target_link_libraries(xmb_particlemotion_test PRIVATE Qt6::Gui)
target_include_directories(xmb_particlemotion_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_particlemotion COMMAND xmb_particlemotion_test)

add_executable(xmb_palettecolor_test tests/palette-color.cpp)
target_link_libraries(xmb_palettecolor_test PRIVATE Qt6::Gui)
target_include_directories(xmb_palettecolor_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_palettecolor COMMAND xmb_palettecolor_test)

add_executable(xmb_splineequivalence_test tests/spline-equivalence.cpp)
target_include_directories(xmb_splineequivalence_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_splineequivalence COMMAND xmb_splineequivalence_test)

add_executable(xmb_splinegpu_test tests/spline-gpu.cpp)
target_link_libraries(xmb_splinegpu_test PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::OpenGL
)
target_include_directories(xmb_splinegpu_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_splinegpu COMMAND xmb_splinegpu_test)
set_tests_properties(xmb_splinegpu PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    SKIP_RETURN_CODE 77
)

add_executable(xmb_outputvisibility_test
    tests/output-visibility.cpp
    src/outputvisibilitycontroller.cpp
    src/outputvisibilitycontroller.h
)
target_link_libraries(xmb_outputvisibility_test PRIVATE Qt6::Core)
target_include_directories(xmb_outputvisibility_test PRIVATE "${CMAKE_SOURCE_DIR}/src")
add_test(NAME xmb_outputvisibility COMMAND xmb_outputvisibility_test)

add_test(NAME xmb_locale_catalog_install
    COMMAND bash "${CMAKE_SOURCE_DIR}/tests/test-locale-catalog-install.sh")

if(NODE_EXECUTABLE)
    add_test(NAME xmb_config_contract
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/config-contract.mjs")
    add_test(NAME xmb_power_save_kwin
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/power-save-kwin.mjs")
    add_test(NAME xmb_render_pause
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/render-pause.mjs")
endif()

if(Python3_Interpreter_FOUND)
    add_test(NAME xmb_kscreen_topology
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test-kscreen-topology.py")
endif()

foreach(test_target IN ITEMS xmb_zoomboundaries_test xmb_meshvisibility_test xmb_meshgeometry_test xmb_particlegeometry_test xmb_palettecolor_test xmb_outputvisibility_test xmb_entropy_test)
    if(MSVC)
        target_compile_options(${test_target} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_target} PRIVATE -UNDEBUG)
    endif()
endforeach()

set_target_properties(xmbnativeplugin PROPERTIES
    OUTPUT_NAME "xmbnativeplugin"
    LIBRARY_OUTPUT_DIRECTORY "${PLUGIN_DIR}"
)
