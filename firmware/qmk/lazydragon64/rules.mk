# The dragon screen talks to the OLED itself, from its own thread (see dragon_screen.c).
I2C_DRIVER_REQUIRED = yes
SRC += dragon_screen.c flight_scene.c snack_scene.c # the right half's screens: snack_scene.c, or flight_scene.c

# Dungeon Breath, the default effect (rgb_matrix_kb.inc)
RGB_MATRIX_CUSTOM_KB = yes
