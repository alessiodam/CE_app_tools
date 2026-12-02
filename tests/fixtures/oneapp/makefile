NAME = OneApp
PROGRAM = ONEAPP
DESCRIPTION = "CEagle fixture"
APPLICATION = YES
APPLICATION_DESCRIPTION = "CEagle fixture"
CFLAGS = -Wall -Wextra -Oz
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack
APP_TOOLS ?= ../../..
include $(shell cedev-config --makefile)
include $(APP_TOOLS)/app.mk
