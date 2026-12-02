APP_TOOLS_DIR := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))
APP_TOOLS_BUILD = obj/$(PROGRAM)/$(OBJDIR)

build: $(BINDIR)/$(PROGRAM).8xp

$(BINDIR)/$(PROGRAM).8xp: $(BINDIR)/$(TARGET) $(wildcard $(APP_TOOLS_DIR)/src/* $(APP_TOOLS_DIR)/installer/src/*) \
		$(APP_TOOLS_DIR)/installer/pack.py $(APP_TOOLS_DIR)/installer/makefile
	$(Q)$(MAKE) -C $(APP_TOOLS_DIR)/installer NAME=$(PROGRAM) DESCRIPTION='$(DESCRIPTION)' ICON=$(abspath $(ICON)) \
		APP=$(abspath $(BINDIR)/$(TARGET)) OBJDIR=$(APP_TOOLS_BUILD) BINDIR=$(APP_TOOLS_BUILD)/bin
	$(Q)cp $(APP_TOOLS_DIR)/installer/$(APP_TOOLS_BUILD)/bin/$(PROGRAM).8xp $@
