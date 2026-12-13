set(hatsu_dir ${CMAKE_CURRENT_LIST_DIR}/../../angrymiao/hatsu)
target_sources(app PRIVATE ${hatsu_dir}/fn.c ${hatsu_dir}/indicator.c)
# Upstream groups peripheral events with local battery sampling. This USB
# receiver proxies the two remote gauges but has no battery of its own.
if(NOT CONFIG_ZMK_BATTERY_REPORTING)
  target_sources(app PRIVATE ${CMAKE_SOURCE_DIR}/src/events/battery_state_changed.c)
endif()
