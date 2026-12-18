PICOWARE_MICROPYTHON_DIR := $(USERMOD_DIR)/../../..
C_MOD_DIR := $(PICOWARE_MICROPYTHON_DIR)/c

SRC_USERMOD += $(USERMOD_DIR)/c_mp.c
SRC_USERMOD += $(C_MOD_DIR)/lib.c
SRC_USERMOD += $(C_MOD_DIR)/io.c
SRC_USERMOD += $(C_MOD_DIR)/pshell/cc/cc.c
SRC_USERMOD += $(C_MOD_DIR)/pshell/cc/cc_malloc.c
SRC_USERMOD += $(C_MOD_DIR)/pshell/cc/cc_peep.c
SRC_USERMOD += $(C_MOD_DIR)/pshell/cc/cc_printf_desktop.c
SRC_USERMOD += $(C_MOD_DIR)/pshell/disassembler/armdisasm.c

CFLAGS_USERMOD += -I$(C_MOD_DIR)
CFLAGS_USERMOD += -I$(C_MOD_DIR)/pshell/cc
CFLAGS_USERMOD += -I$(C_MOD_DIR)/pshell/disassembler
CFLAGS_USERMOD += -DPSHELL_MICROPYTHON
CFLAGS_USERMOD += -DDESKTOP

# The Desktop build supplies a static ARM backend or uses the system library.
ifneq ($(PICOWARE_UNICORN_DIR),)
DESKTOP_UNICORN_CFLAGS := -I$(PICOWARE_UNICORN_DIR)/include
DESKTOP_UNICORN_LIBS := $(PICOWARE_UNICORN_DIR)/lib/libunicorn.a -lpthread -lm
else ifeq ($(shell pkg-config --atleast-version=2.0 unicorn 2>/dev/null && echo yes),yes)
DESKTOP_UNICORN_CFLAGS := $(shell pkg-config --cflags unicorn)
DESKTOP_UNICORN_LIBS := $(shell pkg-config --libs unicorn)
endif
ifneq ($(DESKTOP_UNICORN_LIBS),)
SRC_USERMOD += $(USERMOD_DIR)/desktop_c.c
CFLAGS_USERMOD += -DPICOWARE_DESKTOP_UNICORN -I$(USERMOD_DIR) $(DESKTOP_UNICORN_CFLAGS)
LDFLAGS_USERMOD += $(DESKTOP_UNICORN_LIBS)
endif
