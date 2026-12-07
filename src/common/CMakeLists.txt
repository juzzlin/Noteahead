set(HEADER_FILES
    constants.hpp
    denormal_protection.hpp
    git_revision.hpp
    parameter_mapper.hpp
    semantic_version.hpp
    theme_preset.hpp
    utils.hpp
    waveform_generator.hpp
    xml/application_attributes.hpp
    xml/project_reader.hpp
    xml/project_writer.hpp
)

set(SOURCE_FILES
    constants.cpp
    parameter_mapper.cpp
    semantic_version.cpp
    utils.cpp
    waveform_generator.cpp
    xml/application_attributes.cpp
)

# The Git commit is looked up on every build, not only at configure time; the file is rewritten only
# when the commit or its dirty flag changes. See cmake/GitRevision.cmake.
set(NOTEAHEAD_GIT_COMMIT "" CACHE STRING "Git commit to stamp the build with when the sources are not a Git checkout")
set(GIT_REVISION_FILE ${CMAKE_CURRENT_BINARY_DIR}/git_revision.cpp)
add_custom_target(git_revision
    COMMAND ${CMAKE_COMMAND}
        -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
        -DOUTPUT=${GIT_REVISION_FILE}
        -DCOMMIT_OVERRIDE=${NOTEAHEAD_GIT_COMMIT}
        -P ${CMAKE_SOURCE_DIR}/cmake/GitRevision.cmake
    BYPRODUCTS ${GIT_REVISION_FILE}
    COMMENT "Checking the Git commit"
    VERBATIM
)

add_library(${CommonLibName} STATIC ${HEADER_FILES} ${SOURCE_FILES} ${GIT_REVISION_FILE})
add_dependencies(${CommonLibName} git_revision)

target_include_directories(${CommonLibName} PUBLIC ..)

target_link_libraries(${CommonLibName} PUBLIC SimpleLogger_static Qt6::Core Qt6::Quick)
