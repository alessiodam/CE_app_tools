APP_TOOLS_DIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
APP_TOOLS_BUILD = obj/$(PROGRAM)/$(OBJDIR)
APP_PARTS ?= $(shell printf '%.6s' '$(PROGRAM)')
APP_INLINE_MAX ?= 60000

build: $(BINDIR)/$(PROGRAM).8xp

$(BINDIR)/$(PROGRAM).8xp: $(BINDIR)/$(TARGET) $(wildcard $(APP_TOOLS_DIR)/src/* $(APP_TOOLS_DIR)/installer/src/*) \
		$(APP_TOOLS_DIR)/installer/pack.py $(APP_TOOLS_DIR)/installer/makefile
	$(Q)$(MAKE) -C $(APP_TOOLS_DIR)/installer NAME=$(PROGRAM) DESCRIPTION='$(DESCRIPTION)' ICON=$(abspath $(ICON)) \
		APP=$(abspath $(BINDIR)/$(TARGET)) PARTS=$(APP_PARTS) INLINE_MAX=$(APP_INLINE_MAX) \
		OBJDIR=$(APP_TOOLS_BUILD) BINDIR=$(APP_TOOLS_BUILD)/bin
	$(Q)rm -f $(BINDIR)/$(APP_PARTS)[0-9]*.8xv
	$(Q)cp $(APP_TOOLS_DIR)/installer/$(APP_TOOLS_BUILD)/bin/$(PROGRAM).8xp $(APP_TOOLS_DIR)/installer/$(APP_TOOLS_BUILD)/parts/* $(BINDIR)/ 2>/dev/null || \
		cp $(APP_TOOLS_DIR)/installer/$(APP_TOOLS_BUILD)/bin/$(PROGRAM).8xp $(BINDIR)/
