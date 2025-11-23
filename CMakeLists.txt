cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(Zane_Sys_nRF9151)
zephyr_compile_definitions(PROJECT_NAME=${PROJECT_NAME})

# NORDIC SDK APP START
target_sources(app PRIVATE src/main.c)
target_sources_ifdef(CONFIG_SHELL app PRIVATE src/shell.c)
zephyr_include_directories(src)
# NORDIC SDK APP END

# Add the component app_lwm2m_obj
target_sources(app PRIVATE
    components/app_lwm2m_obj/app_lwm2m_obj.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_lwm2m_obj
)

# Add the component app_events
target_sources(app PRIVATE
    components/app_events/app_events.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_events
)

# Add the component app_ui
target_sources(app PRIVATE
    components/app_ui/app_ui.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_ui
)

# Add the component app_gnss
target_sources(app PRIVATE
    components/app_gnss/app_gnss.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_gnss
)

# Add the component app_mcp9800
target_sources(app PRIVATE
    components/app_mcp9800/app_mcp9800.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_mcp9800
)

# Add the component app_lis2dw12tr
target_sources(app PRIVATE
    components/app_lis2dw12tr/app_lis2dw12tr.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_lis2dw12tr
)

# Add the component app_lte
target_sources(app PRIVATE
    components/app_lte/app_lte.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_lte
)

# Add the component app_lwm2m
target_sources(app PRIVATE
    components/app_lwm2m/app_lwm2m.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_lwm2m
)

# Add the component app_common
target_sources(app PRIVATE
    components/app_common/app_common.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_common
)

# Add the component app_sleep
target_sources(app PRIVATE
    components/app_sleep/app_sleep.c)
target_include_directories(app
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/components/app_sleep
)
