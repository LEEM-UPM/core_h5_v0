cmake_minimum_required(VERSION 3.22)

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

set(CMAKE_PROJECT_NAME core_h7_v0)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# 2. Global Configuration Definition
add_library(project_config INTERFACE)
target_include_directories(project_config INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/config)
target_compile_definitions(project_config INTERFACE 
    TX_INCLUDE_USER_DEFINE_FILE
    FX_INCLUDE_USER_DEFINE_FILE
)

add_executable(${CMAKE_PROJECT_NAME}
    # shared
    Core/Inc/ASPID_FDCAN_NETWORK.h
    Core/Inc/core_fdcan.h
    Core/Inc/gnc_app.h

    # shared
    gnc/code/shared/rt_nonfinite.h
    gnc/code/shared/rtGetInf.h
    gnc/code/shared/rtGetNaN.h
    gnc/code/shared/rtwtypes.h

    # state_machine
    gnc/code/state_machine/rtmodel.h
    gnc/code/state_machine/state_machine.h
    gnc/code/state_machine/state_machine_private.h
    gnc/code/state_machine/state_machine_types.h
    
    # gc
    gnc/code/gc/gc_private.h
    gnc/code/gc/gc_types.h
    gnc/code/gc/gc.h
    gnc/code/gc/rtmodel.h
    )

add_subdirectory(cmake/stm32cubemx)
add_subdirectory(third_party/middlewares/threadx)
add_subdirectory(third_party/middlewares/filex)
add_subdirectory(bsp)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # poc/usd_filex_dma/main.c
    # poc/blinking_led.c
    # poc/fdcan_example.c
    Core/Src/ASPID_FDCAN_NETWORK.c
    Core/Src/core_fdcan.c
    Core/Src/gnc_app.c

    # shared 
    gnc/code/shared/rt_nonfinite.c
    gnc/code/shared/rtGetInf.c
    gnc/code/shared/rtGetNaN.c

    # guidance and control 
    gnc/code/gc/gc.c
    gnc/code/gc/gc_data.c

    # navigation 
    gnc/code/nav/nav_data.c
    gnc/code/nav/nav.c
    
    # statemachine
    gnc/code/state_machine/state_machine.c
    poc/main.c
)

target_include_directories(${PROJECT_NAME} PRIVATE
    Core/Inc
    gnc/code/shared
    gnc/code/gc
    gnc/code/nav
    gnc/code/state_machine
)

target_link_libraries(${PROJECT_NAME}
    project_config
    bsp_filex_sd_driver
    threadx
    filex
    stm32cubemx
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)