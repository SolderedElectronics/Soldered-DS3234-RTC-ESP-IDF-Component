idf_component_register(SRCS "src/soldered_ds3234.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_driver_spi esp_driver_gpio)
