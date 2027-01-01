DESKTOP_PICO_GTA_MOD_DIR := $(USERMOD_DIR)
USERMOD_DIR := $(DESKTOP_PICO_GTA_MOD_DIR)/../../../PicoGTA
include $(USERMOD_DIR)/micropython.mk
USERMOD_DIR := $(DESKTOP_PICO_GTA_MOD_DIR)

# Sound now belongs to the engine, but the shared Makefile still lists it.
SRC_USERMOD_LIB_CXX := $(filter-out $(PICO_GTA_MOD_DIR)/PicoGTA/src/sound.cpp,$(SRC_USERMOD_LIB_CXX))

# Include firmware sources still missing from the shared Makefile.
DESKTOP_PICO_GTA_EXTRA := $(addprefix $(PICO_GTA_MOD_DIR)/PicoGTA/src/,projectile.cpp traffic_light.cpp weapon.cpp)
DESKTOP_PICO_GTA_MISSING := $(filter-out $(SRC_USERMOD_LIB_CXX),$(DESKTOP_PICO_GTA_EXTRA))
SRC_USERMOD_LIB_CXX += $(DESKTOP_PICO_GTA_MISSING)
