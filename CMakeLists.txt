cmake_minimum_required(VERSION 3.21)

project(HouseM LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(HOUSEM_BUILD_GUI "Compila a interface gráfica (requer Qt 6)" ON)

# ---------------------------------------------------------------------------
# Núcleo (Model + Storage): não depende de Qt e pode ser compilado/testado sozinho.
# ---------------------------------------------------------------------------
# Se algum arquivo do back end der problema no seu compilador, desligue esta
# opção para compilar só o mínimo (Task + TaskService) que a interface usa hoje.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS src/main/model/*.cpp)
add_library(HouseMCore STATIC ${CORE_SOURCES})

target_include_directories(HouseMCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/main")

if(NOT HOUSEM_BUILD_GUI)
    return()
endif()

# ---------------------------------------------------------------------------
# Interface gráfica (View + Controller)
# ---------------------------------------------------------------------------
find_package(Qt6 REQUIRED COMPONENTS Widgets)

# Liga AUTOMOC/AUTORCC/AUTOUIC (necessários para Q_OBJECT, signals e slots).
qt_standard_project_setup()

qt_add_executable(HouseM
    src/main/main.cpp

    # Controller: ponte entre as telas e o TaskService
    src/main/controller/TaskController.cpp
    src/main/controller/TaskController.hpp

    # View
    src/main/view/Theme/Theme.cpp
    src/main/view/Theme/Theme.hpp
    src/main/view/Common/TaskFormat.cpp
    src/main/view/Common/TaskFormat.hpp
    src/main/view/TaskDialog/TaskDialog.cpp
    src/main/view/TaskDialog/TaskDialog.hpp
    src/main/view/MainWindow/MainWindow.cpp
    src/main/view/MainWindow/MainWindow.hpp
    src/main/view/TasksPage/TasksPage.cpp
    src/main/view/TasksPage/TasksPage.hpp
)

target_link_libraries(HouseM PRIVATE
    HouseMCore
    Qt6::Widgets
)

# No Windows, inicia como aplicação gráfica sem janela de terminal.
set_target_properties(HouseM PROPERTIES
    WIN32_EXECUTABLE ON
)
