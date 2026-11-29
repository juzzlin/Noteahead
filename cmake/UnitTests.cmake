# Registers a unit test into a grouped test runner executable (or standalone when ENABLE_GROUPED_TESTS=OFF).
#
# Parameters:
#   GUI                 - Test requires QGuiApplication and offscreen platform in headless CI
#   NAME <name>         - CTest name and suite identifier
#   GROUP <group>       - Runner group: domain_tests, device_plugin_tests, effect_plugin_tests, application_tests, gui_tests
#   SOURCES <files...>  - Test source/header paths relative to CMAKE_CURRENT_SOURCE_DIR
#   COMPILE_DEFINITIONS - Optional compile definitions applied to test .cpp files
function(noteahead_add_unit_test)
    cmake_parse_arguments(TEST "GUI" "NAME;GROUP" "SOURCES;COMPILE_DEFINITIONS" ${ARGN})
    if(TEST_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "Unknown arguments to noteahead_add_unit_test in ${CMAKE_CURRENT_SOURCE_DIR}: ${TEST_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT TEST_NAME OR NOT TEST_GROUP OR NOT TEST_SOURCES)
        message(FATAL_ERROR "noteahead_add_unit_test requires NAME, GROUP, and SOURCES in ${CMAKE_CURRENT_SOURCE_DIR}")
    endif()

    set(VALID_GROUPS domain_tests device_plugin_tests effect_plugin_tests application_tests gui_tests)
    if(NOT TEST_GROUP IN_LIST VALID_GROUPS)
        message(FATAL_ERROR "Unknown test group '${TEST_GROUP}' for ${TEST_NAME} in ${CMAKE_CURRENT_SOURCE_DIR}")
    endif()

    set(ABS_SOURCES)
    foreach(SRC ${TEST_SOURCES})
        if(IS_ABSOLUTE "${SRC}")
            set(ABS_SRC "${SRC}")
        else()
            set(ABS_SRC "${CMAKE_CURRENT_SOURCE_DIR}/${SRC}")
        endif()
        list(APPEND ABS_SOURCES "${ABS_SRC}")
        if(TEST_COMPILE_DEFINITIONS AND SRC MATCHES "\\.cpp$")
            foreach(DEF ${TEST_COMPILE_DEFINITIONS})
                set_property(GLOBAL APPEND PROPERTY NOTEAHEAD_TEST_SOURCE_DEFS "${ABS_SRC}|${DEF}")
            endforeach()
        endif()
    endforeach()

    if(TEST_GUI)
        set(IS_GUI "1")
    else()
        set(IS_GUI "0")
    endif()

    set_property(GLOBAL APPEND PROPERTY NOTEAHEAD_TEST_GROUP_${TEST_GROUP}_SOURCES ${ABS_SOURCES})
    set_property(GLOBAL APPEND PROPERTY NOTEAHEAD_TEST_GROUP_${TEST_GROUP}_TESTS "${TEST_NAME}|${IS_GUI}")

    string(JOIN "|" SOURCES_JOINED ${ABS_SOURCES})
    string(JOIN "|" DEFS_JOINED ${TEST_COMPILE_DEFINITIONS})
    set_property(GLOBAL APPEND PROPERTY NOTEAHEAD_ALL_STANDALONE_TESTS "${TEST_NAME}^${TEST_GROUP}^${IS_GUI}^${SOURCES_JOINED}^${DEFS_JOINED}")
endfunction()

function(_noteahead_link_test_group TARGET GROUP)
    if(GROUP STREQUAL "domain_tests")
        target_link_libraries(${TARGET} PRIVATE
            $<LINK_GROUP:RESCAN,ApplicationLib,InfraLib,DomainLib>
            CommonLib
            SimpleLogger_static
            Qt${QT_VERSION_MAJOR}::Test
        )
    elseif(GROUP STREQUAL "device_plugin_tests" OR GROUP STREQUAL "effect_plugin_tests")
        target_link_libraries(${TARGET} PRIVATE
            ViewLib
            $<LINK_GROUP:RESCAN,ApplicationLib,InfraLib,DomainLib>
            CommonLib
            SimpleLogger_static
            Qt${QT_VERSION_MAJOR}::Test
        )
    elseif(GROUP STREQUAL "application_tests")
        target_link_libraries(${TARGET} PRIVATE
            AppResources
            ViewLib
            $<LINK_GROUP:RESCAN,ApplicationLib,InfraLib,DomainLib>
            CommonLib
            SimpleLogger_static
            Qt${QT_VERSION_MAJOR}::Test
        )
    elseif(GROUP STREQUAL "gui_tests")
        target_link_libraries(${TARGET} PRIVATE
            ViewLib
            $<LINK_GROUP:RESCAN,ApplicationLib,InfraLib,DomainLib>
            CommonLib
            SimpleLogger_static
            Qt${QT_VERSION_MAJOR}::Test
            Qt${QT_VERSION_MAJOR}::Gui
            Qt${QT_VERSION_MAJOR}::Quick
        )
    endif()
endfunction()

function(noteahead_finalize_unit_tests)
    get_property(SOURCE_DEFS GLOBAL PROPERTY NOTEAHEAD_TEST_SOURCE_DEFS)
    foreach(ITEM ${SOURCE_DEFS})
        string(FIND "${ITEM}" "|" SEP_POS)
        string(SUBSTRING "${ITEM}" 0 ${SEP_POS} SRC_PATH)
        math(EXPR DEF_START "${SEP_POS} + 1")
        string(SUBSTRING "${ITEM}" ${DEF_START} -1 DEF_VAL)
        set_property(SOURCE "${SRC_PATH}" APPEND PROPERTY COMPILE_DEFINITIONS "${DEF_VAL}")
    endforeach()

    set(EXCLUDE_FLAG "")
    if(EXCLUDE_TESTS_FROM_ALL)
        set(EXCLUDE_FLAG EXCLUDE_FROM_ALL)
    endif()

    set(ALL_TEST_TARGETS)

    if(ENABLE_GROUPED_TESTS)
        set(GROUPS domain_tests device_plugin_tests effect_plugin_tests application_tests gui_tests)
        foreach(GROUP ${GROUPS})
            get_property(GROUP_SOURCES GLOBAL PROPERTY NOTEAHEAD_TEST_GROUP_${GROUP}_SOURCES)
            get_property(GROUP_TESTS GLOBAL PROPERTY NOTEAHEAD_TEST_GROUP_${GROUP}_TESTS)
            if(NOT GROUP_TESTS)
                continue()
            endif()

            add_executable(${GROUP} ${EXCLUDE_FLAG}
                ${CMAKE_SOURCE_DIR}/src/unit_tests/runner/test_runner_main.cpp
                ${GROUP_SOURCES}
            )
            set_target_properties(${GROUP} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${UNIT_TEST_BASE_DIR})
            target_compile_definitions(${GROUP} PRIVATE NOTEAHEAD_GROUPED_TESTS)
            target_include_directories(${GROUP} PRIVATE
                ${CMAKE_SOURCE_DIR}/src
                ${CMAKE_SOURCE_DIR}/src/contrib/SimpleLogger/src
            )
            _noteahead_link_test_group(${GROUP} ${GROUP})
            list(APPEND ALL_TEST_TARGETS ${GROUP})

            foreach(ENTRY ${GROUP_TESTS})
                string(FIND "${ENTRY}" "|" SEP_POS)
                string(SUBSTRING "${ENTRY}" 0 ${SEP_POS} TEST_NAME)
                math(EXPR GUI_START "${SEP_POS} + 1")
                string(SUBSTRING "${ENTRY}" ${GUI_START} -1 IS_GUI)

                add_test(NAME ${TEST_NAME} COMMAND $<TARGET_FILE:${GROUP}> ${TEST_NAME})
                if(IS_GUI STREQUAL "1")
                    set_tests_properties(${TEST_NAME} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
                endif()
            endforeach()
        endforeach()
    else()
        get_property(STANDALONE_TESTS GLOBAL PROPERTY NOTEAHEAD_ALL_STANDALONE_TESTS)
        foreach(ENTRY ${STANDALONE_TESTS})
            string(REPLACE "^" ";" PARTS "${ENTRY}")
            list(GET PARTS 0 TEST_NAME)
            list(GET PARTS 1 GROUP)
            list(GET PARTS 2 IS_GUI)
            list(GET PARTS 3 SOURCES_JOINED)
            string(REPLACE "|" ";" TEST_SOURCES "${SOURCES_JOINED}")

            add_executable(${TEST_NAME} ${EXCLUDE_FLAG} ${TEST_SOURCES})
            set_target_properties(${TEST_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${UNIT_TEST_BASE_DIR})
            target_include_directories(${TEST_NAME} PRIVATE
                ${CMAKE_SOURCE_DIR}/src
                ${CMAKE_SOURCE_DIR}/src/contrib/SimpleLogger/src
            )
            _noteahead_link_test_group(${TEST_NAME} ${GROUP})
            list(APPEND ALL_TEST_TARGETS ${TEST_NAME})

            add_test(NAME ${TEST_NAME} COMMAND $<TARGET_FILE:${TEST_NAME}>)
            if(IS_GUI STREQUAL "1")
                set_tests_properties(${TEST_NAME} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
            endif()
        endforeach()
    endif()

    if(ALL_TEST_TARGETS)
        add_custom_target(unit_tests DEPENDS ${ALL_TEST_TARGETS})
    endif()
endfunction()
