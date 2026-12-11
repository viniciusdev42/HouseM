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

# ---------------------------------------------------------------------------
# Testes unitários: cada src/test/**/*_test.cpp vira um executável próprio
# (tem seu próprio main) ligado ao núcleo. Rode com:  ctest --test-dir build
# ---------------------------------------------------------------------------
option(HOUSEM_BUILD_TESTS "Compila e registra os testes unitários (ctest)" ON)

if(HOUSEM_BUILD_TESTS)
    enable_testing()

    # Alguns testes (disk_manager, page_manager...) criam arquivos temporários;
    # eles rodam numa pasta própria para não sujar a raiz do build.
    set(HOUSEM_TEST_DIR "${CMAKE_CURRENT_BINARY_DIR}/test_work")
    file(MAKE_DIRECTORY "${HOUSEM_TEST_DIR}")

    file(GLOB_RECURSE HOUSEM_TEST_SOURCES CONFIGURE_DEPENDS src/test/*_test.cpp)
    foreach(test_source ${HOUSEM_TEST_SOURCES})
        get_filename_component(test_name "${test_source}" NAME_WE)
        add_executable(${test_name} "${test_source}")
        target_link_libraries(${test_name} PRIVATE HouseMCore)
        add_test(NAME ${test_name}
                 COMMAND ${test_name}
                 WORKING_DIRECTORY "${HOUSEM_TEST_DIR}")
    endforeach()
endif()

if(NOT HOUSEM_BUILD_GUI)
    return()
endif()

# ---------------------------------------------------------------------------
# Interface gráfica (View + Controller)
# ---------------------------------------------------------------------------
find_package(Qt6 REQUIRED COMPONENTS Widgets)

# Liga AUTOMOC/AUTORCC/AUTOUIC (necessários para Q_OBJECT, signals e slots).
qt_standard_project_setup()

# Os caminhos abaixo precisam bater EXATAMENTE com os nomes reais em disco
# (minúsculas e snake_case). Em Linux/macOS o sistema de arquivos diferencia
# maiúsculas de minúsculas, então "TaskController.cpp" != "task_controller.cpp".
qt_add_executable(HouseM
    src/main/main.cpp

    # Controller: ponte entre as telas e o TaskService
    src/main/controller/task_controller.cpp
    src/main/controller/task_controller.hpp

    # View
    src/main/view/theme/theme.cpp
    src/main/view/theme/theme.hpp
    src/main/view/common/task_format.cpp
    src/main/view/common/task_format.hpp
    src/main/view/dialogs/task_dialog.cpp
    src/main/view/dialogs/task_dialog.hpp
    src/main/view/windows/main_window.cpp
    src/main/view/windows/main_window.hpp
    src/main/view/task_page/task_page.cpp
    src/main/view/task_page/task_page.hpp
)

target_link_libraries(HouseM PRIVATE
    HouseMCore
    Qt6::Widgets
)

# No Windows, inicia como aplicação gráfica sem janela de terminal.
set_target_properties(HouseM PROPERTIES
    WIN32_EXECUTABLE ON
)