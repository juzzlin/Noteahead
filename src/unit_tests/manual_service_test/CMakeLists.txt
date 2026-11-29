noteahead_add_unit_test(
    NAME manual_service_test
    GROUP application_tests
    SOURCES
        manual_service_test.cpp
        manual_service_test.hpp
    COMPILE_DEFINITIONS
        MANUAL_HTML_PATH="${CMAKE_SOURCE_DIR}/src/view/qml/Manual.html"
)
