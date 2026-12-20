# Keyball39 (wireless, ZMK) custom OLED screen.
# Off unless CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y (config/keyball39.conf); then the ZMK built-in
# screen is replaced. Designs are chosen with the KB39_OLED_THEME choice (Kconfig.defconfig).
if(CONFIG_ZMK_DISPLAY AND CONFIG_KB39_OLED_CUSTOM)
  zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)
  zephyr_library_sources(oled/kb_draw.c)
  zephyr_library_sources(oled/oled_assets.c)

  if(CONFIG_KB39_OLED_THEME_FLAP)
    zephyr_library_sources(oled/kb_flap.c)
    if(NOT CONFIG_ZMK_SPLIT OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
      zephyr_library_sources(oled/screen_flap_central.c)
    else()
      zephyr_library_sources(oled/screen_flap_peripheral.c)
    endif()
  endif()
endif()
