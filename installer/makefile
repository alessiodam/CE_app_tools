NAME ?= INSTALL
DESCRIPTION ?= "App installer"
APP ?=
APP_MAP ?= $(APP:.8ek=.map)
COMPRESSED = NO
ARCHIVED = YES
HAS_PRINTF = NO

CFLAGS = -Wall -Wextra -Oz
ASFLAGS = -I $(OBJDIR)
EXTRA_CSOURCES = ../src/image.c ../src/install.c
EXTRA_ASMSOURCES = ../src/flash.s
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack
DEPS = $(OBJDIR)/app.zx7

include $(shell cedev-config --makefile)

$(OBJDIR)/app.zx7: $(APP) $(APP_MAP) pack.py
	$(Q)$(call MKDIR,$(@D))
	$(Q)python3 pack.py $(APP) $(APP_MAP) $(OBJDIR)/app.bin
	$(Q)$(CONVBIN) -l 1 -j bin -i $(OBJDIR)/app.bin -k bin -c zx7 -o $@
