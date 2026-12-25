if(CONFIG_BALANCER_SIM_PLANT OR CONFIG_BALANCER_MOTOR_HBRIDGE)
  zephyr_library_named(balancer_drivers)
  zephyr_library_include_directories(${BALANCER_DIR}/src) # the plant model in src/core/plant
  zephyr_library_sources_ifdef(CONFIG_BALANCER_SIM_PLANT sim_plant/sim_plant.cpp sim_plant/sim_motor.c
                               sim_plant/sim_qdec.c)
  zephyr_library_sources_ifdef(CONFIG_BALANCER_MOTOR_HBRIDGE motor/hbridge_motor.c)
endif()
