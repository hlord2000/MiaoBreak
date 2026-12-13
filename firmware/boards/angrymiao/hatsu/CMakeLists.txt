target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/recovery.c
                           ${CMAKE_CURRENT_LIST_DIR}/power.c
                           ${CMAKE_CURRENT_LIST_DIR}/indicator.c
                           ${CMAKE_CURRENT_LIST_DIR}/lights.c
                           ${CMAKE_CURRENT_LIST_DIR}/gauge.c)
if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/fn.c)
endif()
