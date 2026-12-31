cmake_minimum_required(VERSION 3.19)

# set the project name
project(sdl3-template)

# add the executable
add_executable(main 
        "src/main.cpp"
        "src/scene.cpp"
)

target_compile_features(main PRIVATE cxx_std_23)
set_property(TARGET main PROPERTY CXX_STANDARD 23)
set_property(TARGET main PROPERTY CXX_STANDARD_REQUIRED ON)

if (MSVC)
        set_property(TARGET main PROPERTY WIN32_EXECUTABLE ON)
        set_property(TARGET main PROPERTY VS_DPI_AWARE "PerMonitor")
        target_compile_options(main PRIVATE /Zc:__cplusplus)
endif ()

find_package(SDL3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(SDL3_shadercross CONFIG REQUIRED)
find_package(unofficial-shaderc CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(directx-dxc CONFIG QUIET)
find_package(fastgltf CONFIG REQUIRED)

target_link_libraries(main PRIVATE
        SDL3::SDL3 
        imgui::imgui
        glm::glm
        SDL3_shadercross::SDL3_shadercross
        fastgltf::fastgltf
)

find_program(SHADERCROSS_EXECUTABLE
    NAMES shadercross
    HINTS "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/sdl3-shadercross"
    REQUIRED
)

find_program(GLSLC_EXECUTABLE
    NAMES glslc
    HINTS "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/shaderc"
    REQUIRED
)

function(target_compile_shaders TARGET_NAME)
    set(SHADER_OUTPUTS "")

    foreach(SHADER_SRC IN LISTS ARGN)
        get_filename_component(SHADER_ABS "${SHADER_SRC}" ABSOLUTE)
        get_filename_component(SHADER_NAME "${SHADER_SRC}" NAME)
        set(OUT_SPV "${CMAKE_CURRENT_BINARY_DIR}/shaders/${SHADER_NAME}.spv")
        set(OUT_MSL "${CMAKE_CURRENT_BINARY_DIR}/shaders/${SHADER_NAME}.msl")

        add_custom_command(
            OUTPUT "${OUT_SPV}" "${OUT_MSL}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
            COMMAND "${GLSLC_EXECUTABLE}" "${SHADER_ABS}" -o "${OUT_SPV}"
            COMMAND "${SHADERCROSS_EXECUTABLE}" "${OUT_SPV}" -o "${OUT_MSL}"
            DEPENDS "${SHADER_ABS}"
            COMMENT "Compiling shader ${SHADER_NAME} with shadercross"
            VERBATIM
        )

        if (directx-dxc_FOUND)
            set(OUT_DXIL "${CMAKE_CURRENT_BINARY_DIR}/shaders/${SHADER_NAME}.dxil")
            add_custom_command(
                OUTPUT "${OUT_DXIL}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
                COMMAND "${SHADERCROSS_EXECUTABLE}" "${OUT_SPV}" -o "${OUT_DXIL}"
                DEPENDS "${OUT_SPV}"
                COMMENT "Compiling shader ${SHADER_NAME} to DXIL with shadercross"
                VERBATIM
            )
            list(APPEND SHADER_OUTPUTS "${OUT_DXIL}")
        endif()

        list(APPEND SHADER_OUTPUTS "${OUT_SPV}" "${OUT_MSL}")
    endforeach()

    add_custom_target(${TARGET_NAME}_Shaders
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>/shaders"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${SHADER_OUTPUTS} "$<TARGET_FILE_DIR:${TARGET_NAME}>/shaders"
        DEPENDS ${SHADER_OUTPUTS}
        VERBATIM
    )
    add_dependencies(${TARGET_NAME} ${TARGET_NAME}_Shaders)
endfunction()

target_compile_shaders(main
    shaders/positions.vert
    shaders/solidcolor.frag
)

function(copy_resources)
        set(oneValueArgs TARGET TARGET)
        set(multiValueArgs TARGET INPUT)
        set(oneValueArgs DESTINATION)

        cmake_parse_arguments(COPY_RESOURCES "${options}" "${oneValueArgs}"
                "${multiValueArgs}" ${ARGN}
        )

        file(GLOB COPY_RESOURCES_INPUT_FILES ${COPY_RESOURCES_INPUT})

        add_custom_target(${COPY_RESOURCES_TARGET} ALL
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:main>/${COPY_RESOURCES_DESTINATION}/"
                COMMAND ${CMAKE_COMMAND} -E copy ${COPY_RESOURCES_INPUT_FILES} "$<TARGET_FILE_DIR:main>/${COPY_RESOURCES_DESTINATION}/"
        )
endfunction()

copy_resources(
    TARGET CopyAssets
    DESTINATION assets
    INPUT assets/cube.glb
)