NAME ?= INSTALL
DESCRIPTION ?= "App installer"
APP ?=
APP_MAP ?= $(APP:.8ek=.map)
PARTS ?= $(shell printf '%.6s' '$(NAME)')
INLINE_MAX ?= 60000
COMPRESSED = NO
ARCHIVED = YES
HAS_PRINTF = NO

CFLAGS = -Wall -Wextra -Oz
ASFLAGS = -I $(OBJDIR)
EXTRA_CSOURCES = ../src/image.c ../src/install.c
EXTRA_ASMSOURCES = ../src/flash.s
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack
DEPS = $(OBJDIR)/payload.bin

include $(shell cedev-config --makefile)

$(OBJDIR)/payload.bin: $(APP) $(APP_MAP) pack.py makefile
	$(Q)$(call MKDIR,$(@D))
	$(Q)python3 pack.py $(APP) $(APP_MAP) $(OBJDIR) $(PARTS) $(INLINE_MAX) $(CONVBIN) $(OBJDIR)/parts

$(OBJDIR)/src/payload.s.o: $(OBJDIR)/payload.bin
