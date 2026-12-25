# Zephyr module build. ZEPHYR_CURRENT_MODULE_DIR is firmware/.
set(BALANCER_DIR ${ZEPHYR_CURRENT_MODULE_DIR})

zephyr_include_directories(${BALANCER_DIR}/include)

add_subdirectory(${BALANCER_DIR}/drivers ${CMAKE_CURRENT_BINARY_DIR}/drivers)

if(CONFIG_BALANCER)
  add_subdirectory(${BALANCER_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/src)
endif()
