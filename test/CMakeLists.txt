cmake_minimum_required(VERSION 3.18.0)
project(ayab_test)

set(CMAKE_CXX_STANDARD 11 CACHE STRING "Set the C++ standard to be used for compiling")

if(false)
    set(CMAKE_CXX_CLANG_TIDY
        clang-tidy
        -header-filter=.
        -checks=modernize-*,bugprone-*,cppcoreguidelines-*
    )
endif()

find_package(Threads REQUIRED)

add_subdirectory(arduino_mock)

set(SOURCE_DIRECTORY
    ${PROJECT_SOURCE_DIR}/../src/ayab
    )
set(LIBRARY_DIRECTORY
    ${PROJECT_SOURCE_DIR}/../lib
    )

# Includes arduino-mock files directly inplace of original Arduino headers.
set(COMMON_INCLUDES
    ${ARDUINO_MOCK_INCLUDE_DIRS}
    ${ARDUINO_MOCK_LIBS_DIR}/lib/gtest/gtest/src/gtest/googletest/include
    ${ARDUINO_MOCK_LIBS_DIR}/lib/gtest/gtest/src/gtest/googlemock/include
    ${PROJECT_SOURCE_DIR}/mocks
    ${SOURCE_DIRECTORY}
    ${LIBRARY_DIRECTORY}/PacketSerial/src
    )
set(EXTERNAL_LIB_INCLUDES
    ${LIBRARY_DIRECTORY}/Adafruit_MCP23008
    )
set(COMMON_SOURCES
    ${PROJECT_SOURCE_DIR}/test_boards.cpp

    ${SOURCE_DIRECTORY}/encoders.cpp
    ${SOURCE_DIRECTORY}/global_encoders.cpp
    ${PROJECT_SOURCE_DIR}/test_encoders.cpp

    ${SOURCE_DIRECTORY}/solenoids.cpp
    ${SOURCE_DIRECTORY}/global_solenoids.cpp
    ${PROJECT_SOURCE_DIR}/test_solenoids.cpp

    ${SOURCE_DIRECTORY}/beeper.cpp
    ${SOURCE_DIRECTORY}/global_beeper.cpp
    ${PROJECT_SOURCE_DIR}/test_beeper.cpp

    ${SOURCE_DIRECTORY}/com.cpp
    ${SOURCE_DIRECTORY}/global_com.cpp
    ${PROJECT_SOURCE_DIR}/test_com.cpp

    ${SOURCE_DIRECTORY}/tester.cpp
    ${SOURCE_DIRECTORY}/global_tester.cpp
    ${PROJECT_SOURCE_DIR}/test_tester.cpp

    ${SOURCE_DIRECTORY}/global_knitter.cpp
    ${PROJECT_SOURCE_DIR}/mocks/knitter_mock.cpp

    ${SOURCE_DIRECTORY}/global_fsm.cpp
    ${PROJECT_SOURCE_DIR}/mocks/fsm_mock.cpp
    )
set(COMMON_DEFINES
    ARDUINO=1819
    AYAB_TESTS
    )
set(COMMON_FLAGS
    -Wall
    -Wextra
    -Wpedantic
    -Wno-vla
    -Werror
    -Wno-ignored-qualifiers
    --coverage
    -g -Og
    )
set(COMMON_LINKER_FLAGS
    ${ARDUINO_MOCK_LIBS_DIR}/lib/gtest/gtest/src/gtest-build/lib/libgtest.a
    # For some reason the order of libarduinomock and libgmock matter, keep them this way.
    ${ARDUINO_MOCK_LIBS_DIR}/dist/lib/libarduino_mock.a
    ${ARDUINO_MOCK_LIBS_DIR}/lib/gtest/gtest/src/gtest-build/lib/libgmock.a
    ${CMAKE_THREAD_LIBS_INIT}
    --coverage
    )
set(HARD_I2C_LIB
    ${LIBRARY_DIRECTORY}/Adafruit_MCP23008/Adafruit_MCP23008.cpp
    )
function(add_board board)
    set(processor # uno
        __AVR_ATmega168__
        )
    set(I2C_LIB
        ${HARD_I2C_LIB}
        )
    add_executable(${PROJECT_NAME}_${board}
        ${COMMON_SOURCES}
        # External libraries
        ${I2C_LIB}
        )
    target_include_directories(${PROJECT_NAME}_${board}
        PRIVATE
        ${COMMON_INCLUDES}
        ${EXTERNAL_LIB_INCLUDES}
        )
    target_compile_definitions(${PROJECT_NAME}_${board}
        PRIVATE
        ${COMMON_DEFINES}
        ${processor}
        )
    target_compile_options(${PROJECT_NAME}_${board}
        PRIVATE
        ${COMMON_FLAGS}
        )
    target_link_libraries(${PROJECT_NAME}_${board}
        ${COMMON_LINKER_FLAGS}
        )
    add_dependencies(${PROJECT_NAME}_${board} arduino_mock)
endfunction()

add_board(uno)

add_executable(${PROJECT_NAME}_knitter
    ${PROJECT_SOURCE_DIR}/test_all.cpp

    ${SOURCE_DIRECTORY}/global_beeper.cpp
    ${PROJECT_SOURCE_DIR}/mocks/beeper_mock.cpp

    ${SOURCE_DIRECTORY}/global_com.cpp
    ${PROJECT_SOURCE_DIR}/mocks/com_mock.cpp

    ${SOURCE_DIRECTORY}/global_encoders.cpp
    ${PROJECT_SOURCE_DIR}/mocks/encoders_mock.cpp

    ${SOURCE_DIRECTORY}/global_solenoids.cpp
    ${PROJECT_SOURCE_DIR}/mocks/solenoids_mock.cpp

    ${SOURCE_DIRECTORY}/global_tester.cpp
    ${PROJECT_SOURCE_DIR}/mocks/tester_mock.cpp

    ${SOURCE_DIRECTORY}/fsm.cpp
    ${SOURCE_DIRECTORY}/global_fsm.cpp
    ${PROJECT_SOURCE_DIR}/test_fsm.cpp

    ${SOURCE_DIRECTORY}/knitter.cpp
    ${SOURCE_DIRECTORY}/global_knitter.cpp
    ${PROJECT_SOURCE_DIR}/test_knitter.cpp
)
target_include_directories(${PROJECT_NAME}_knitter
    PRIVATE
    ${COMMON_INCLUDES}
    ${EXTERNAL_LIB_INCLUDES}
)
target_compile_definitions(${PROJECT_NAME}_knitter
    PRIVATE
    ${COMMON_DEFINES}
    __AVR_ATmega168__
)
target_compile_options(${PROJECT_NAME}_knitter PRIVATE
    ${COMMON_FLAGS}
)
target_link_libraries(${PROJECT_NAME}_knitter
    ${COMMON_LINKER_FLAGS}
)
add_dependencies(${PROJECT_NAME}_knitter arduino_mock)

# Hardware-specific code of the AYAB-ESP32-P4 board
add_executable(${PROJECT_NAME}_esp32p4
    ${PROJECT_SOURCE_DIR}/test_esp32p4.cpp
    ${PROJECT_SOURCE_DIR}/test_esp32p4_patterns.cpp
    ${PROJECT_SOURCE_DIR}/test_esp32p4_session.cpp
    ${PROJECT_SOURCE_DIR}/test_pattern_fabric.cpp

    ${SOURCE_DIRECTORY}/beeper.cpp
    ${SOURCE_DIRECTORY}/global_beeper.cpp
    ${SOURCE_DIRECTORY}/com.cpp
    ${SOURCE_DIRECTORY}/global_com.cpp
    ${SOURCE_DIRECTORY}/display/machine.cpp
    ${SOURCE_DIRECTORY}/display/model.cpp
    ${SOURCE_DIRECTORY}/encoders.cpp
    ${SOURCE_DIRECTORY}/global_encoders.cpp
    ${SOURCE_DIRECTORY}/fsm.cpp
    ${SOURCE_DIRECTORY}/global_fsm.cpp
    ${SOURCE_DIRECTORY}/knitter.cpp
    ${SOURCE_DIRECTORY}/global_knitter.cpp
    ${SOURCE_DIRECTORY}/patterns/editor.cpp
    ${SOURCE_DIRECTORY}/patterns/fabric.cpp
    ${SOURCE_DIRECTORY}/patterns/job.cpp
    ${SOURCE_DIRECTORY}/patterns/library.cpp
    ${SOURCE_DIRECTORY}/patterns/pattern.cpp
    ${SOURCE_DIRECTORY}/patterns/request.cpp
    ${SOURCE_DIRECTORY}/patterns/store.cpp
    ${SOURCE_DIRECTORY}/patterns/texture.cpp
    ${SOURCE_DIRECTORY}/solenoids.cpp
    ${SOURCE_DIRECTORY}/global_solenoids.cpp
    ${SOURCE_DIRECTORY}/tester.cpp
    ${SOURCE_DIRECTORY}/global_tester.cpp
)
target_include_directories(${PROJECT_NAME}_esp32p4
    PRIVATE
    ${COMMON_INCLUDES}
    ${EXTERNAL_LIB_INCLUDES}
)
target_compile_definitions(${PROJECT_NAME}_esp32p4
    PRIVATE
    ${COMMON_DEFINES}
    ARDUINO_AYAB_ESP32P4
)
target_compile_options(${PROJECT_NAME}_esp32p4 PRIVATE
    ${COMMON_FLAGS}
)
target_link_libraries(${PROJECT_NAME}_esp32p4
    ${COMMON_LINKER_FLAGS}
)
add_dependencies(${PROJECT_NAME}_esp32p4 arduino_mock)

# Screens of the display, downloads LVGL. Run it in an empty directory to get images of all screens.
option(DISPLAY_TESTS "Test the display screens" OFF)
if(DISPLAY_TESTS)
    include(FetchContent)
    set(LV_BUILD_CONF_DIR ${SOURCE_DIRECTORY}/display CACHE PATH "" FORCE)
    set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(lvgl GIT_REPOSITORY https://github.com/lvgl/lvgl.git GIT_TAG v9.6.1 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(lvgl)

    add_executable(${PROJECT_NAME}_display_ui
        ${PROJECT_SOURCE_DIR}/test_display_ui.cpp
        ${PROJECT_SOURCE_DIR}/test_pattern_card.cpp
        ${SOURCE_DIRECTORY}/display/ui.cpp
        ${SOURCE_DIRECTORY}/display/ui_fabric.cpp
        ${SOURCE_DIRECTORY}/display/ui_patterns.cpp
        ${SOURCE_DIRECTORY}/display/ui_widgets.cpp
        ${SOURCE_DIRECTORY}/patterns/card.cpp
        ${SOURCE_DIRECTORY}/patterns/editor.cpp
        ${SOURCE_DIRECTORY}/patterns/fabric.cpp
        ${SOURCE_DIRECTORY}/patterns/image.cpp
        ${SOURCE_DIRECTORY}/patterns/library.cpp
        ${SOURCE_DIRECTORY}/patterns/pattern.cpp
        ${SOURCE_DIRECTORY}/patterns/request.cpp
        ${SOURCE_DIRECTORY}/patterns/store.cpp
        ${SOURCE_DIRECTORY}/patterns/texture.cpp
        ${SOURCE_DIRECTORY}/display/font_row.c
        ${SOURCE_DIRECTORY}/display/font_title.c
    )
    target_include_directories(${PROJECT_NAME}_display_ui
        PRIVATE
        ${COMMON_INCLUDES}
        ${EXTERNAL_LIB_INCLUDES}
    )
    target_compile_definitions(${PROJECT_NAME}_display_ui
        PRIVATE
        ${COMMON_DEFINES}
        ARDUINO_AYAB_ESP32P4
        TEST_IMAGES="${PROJECT_SOURCE_DIR}/images"
    )
    target_link_libraries(${PROJECT_NAME}_display_ui
        lvgl
        ${COMMON_LINKER_FLAGS}
    )
    add_dependencies(${PROJECT_NAME}_display_ui arduino_mock)
endif()

enable_testing()
include(GoogleTest)
gtest_discover_tests(${PROJECT_NAME}_uno TEST_PREFIX uno_ XML_OUTPUT_DIR ./xml_out)
gtest_discover_tests(${PROJECT_NAME}_knitter TEST_PREFIX knitter_ XML_OUTPUT_DIR ./xml_out)
gtest_discover_tests(${PROJECT_NAME}_esp32p4 TEST_PREFIX esp32p4_ XML_OUTPUT_DIR ./xml_out)
