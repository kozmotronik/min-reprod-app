set(COMPONENT_SRCS "main.c" )

set(COMPONENT_PRIV_INCLUDE_DIRS ".")

idf_component_register(SRCS "${COMPONENT_SRCS}"
                       INCLUDE_DIRS "${COMPONENT_PRIV_INCLUDE_DIRS}"
                       REQUIRES lib
                                nvs_flash
                                esp_event
                                relay_chn
                      )