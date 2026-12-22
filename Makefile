# NookStop Nintendo Switch homebrew build.
# Requires the Switch development toolchain and the libraries listed in README.md.
# Usage: make / make clean

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(CURDIR)
.DEFAULT_GOAL := all
include $(DEVKITPRO)/libnx/switch_rules

TARGET      := NookStop
BUILD       := build
SOURCES     := source
DATA        :=
INCLUDES    := source

APP_TITLE   := NookStop
APP_AUTHOR  := Blutoniumm
APP_VERSION := $(shell sed -n 's/^#define NOOKSTOP_VERSION[[:space:]]*"\([^"]*\)".*/\1/p' $(TOPDIR)/source/nookstop.cpp)
ICON        := icon.jpg

ARCH    := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
DEFINES := -DNOOKSTOP_VERSION=\"$(APP_VERSION)\"
CFLAGS  := -g -Wall -O2 -ffunction-sections $(ARCH) $(DEFINES) \
           $(INCLUDE) -D__SWITCH__ \
           `sdl2-config --cflags` `$(PREFIX)pkg-config --cflags freetype2 2>/dev/null` `$(PREFIX)pkg-config --cflags libcurl 2>/dev/null`
CXXFLAGS := $(CFLAGS) -std=gnu++17
ASFLAGS  := -g $(ARCH)
LDFLAGS  = -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS    := `sdl2-config --libs` -lSDL2_ttf `freetype-config --libs 2>/dev/null` \
           -lfreetype -lharfbuzz -lpng -lbz2 -lz -lcurl -lnx
LIBDIRS := $(PORTLIBS) $(LIBNX)

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)
export CFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
export CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
export SFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
export OFILES   := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export LD       := $(CXX)
export INCLUDE  := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                   $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export APP_ICON := $(if $(wildcard $(CURDIR)/$(ICON)),$(CURDIR)/$(ICON),)
export NROFLAGS += --nacp=$(CURDIR)/$(TARGET).nacp $(if $(APP_ICON),--icon=$(APP_ICON),)

.PHONY: all clean $(BUILD)
all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo "Cleaning NookStop build files..."
	@rm -rf $(BUILD) $(TARGET).nro $(TARGET).nacp $(TARGET).elf

else
.PHONY: all
DEPENDS := $(OFILES:.o=.d)

all: $(OUTPUT).nro
$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).nacp: $(TOPDIR)/Makefile
	@echo "nacptool $(TARGET).nacp ($(APP_VERSION))"
	@nacptool --create "$(APP_TITLE)" "$(APP_AUTHOR)" "$(APP_VERSION)" $@

$(OFILES): $(TOPDIR)/Makefile
$(OUTPUT).elf: $(OFILES)
-include $(DEPENDS)
endif
