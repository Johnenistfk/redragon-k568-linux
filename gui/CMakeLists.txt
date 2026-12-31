cmake_minimum_required(VERSION 3.21)
project(k568-luzes LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# 6.6 é a primeira versão com o Shape.CurveRenderer, usado no desenho do Enter.
find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Tudo menos o main.cpp vira uma biblioteca usada pelo app e pelos testes. Assim, cada
# arquivo é compilado uma vez, e um arquivo novo em src/ não exige mudança aqui.
file(GLOB k568-luzes_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM k568-luzes_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(k568-luzes_core STATIC ${k568-luzes_sources})
target_include_directories(k568-luzes_core PUBLIC src)
target_link_libraries(k568-luzes_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(k568-luzes_core PUBLIC -Wall -Wextra)

add_executable(k568-luzes src/main.cpp src/resources.qrc)
target_link_libraries(k568-luzes PRIVATE k568-luzes_core)

# Os testes carregam o Main.qml de verdade, então também levam os recursos.
enable_testing()
add_executable(k568-luzes_tests tests/k568-luzes_tests.cpp src/resources.qrc)
target_link_libraries(k568-luzes_tests PRIVATE k568-luzes_core Qt6::Test)
add_test(NAME k568-luzes_tests COMMAND k568-luzes_tests)
set_tests_properties(k568-luzes_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` (feito pelo `make gui`) põe o app no menu.
include(GNUInstallDirs)
install(TARGETS k568-luzes RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/k568-luzes.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/k568-luzes.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ../LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/k568-luzes)
