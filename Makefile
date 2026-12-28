.SUFFIXES:

ifeq ($(strip $(PSL1GHT)),)
$(error Please set PSL1GHT in your environment, e.g. /usr/local/ps3dev)
endif

TITLE		:= Nightfall Precinct
APPID		:= HORROR001
CONTENTID	:= UP0001-HORROR001_00-0000000000000000
TARGET		:= NightfallPrecinct
ICON0		:= $(CURDIR)/ICON0.PNG

include $(PSL1GHT)/ppu_rules

export LD	:= $(CC)
.DEFAULT_GOAL := all

BUILD		:= build
SOURCES		:= source
CFILES		:= main.c graphics.c game_world.c assets_proc.c
OFILES		:= $(addprefix $(BUILD)/,$(CFILES:.c=.o))
DEPS		:= $(OFILES:.o=.d)

OUTPUT		:= $(CURDIR)/$(TARGET)
ELF		:= $(OUTPUT).elf
EBOOT		:= $(CURDIR)/EBOOT.BIN
GAME_PKG	:= $(CURDIR)/GAME.pkg
SFO_FILE	:= $(CURDIR)/PARAM.SFO
ICON_FILE	:= $(CURDIR)/ICON0.PNG
PKG_TREE	:= $(CURDIR)/$(BUILD)/pkg_tree

INCLUDE		:= -I$(CURDIR)/source $(LIBPSL1GHT_INC) -I$(PORTLIBS)/include
LIBPATHS	:= -L$(PORTLIBS)/lib $(LIBPSL1GHT_LIB)
LIBS		:= -ltiny3d -lrsx -lsimdmath -lgcm_sys -lio -lsysutil -laudio -lpngdec -lsysmodule -lrt -llv2 -lm

CFLAGS		:= -O2 -Wall -std=gnu99 -mcpu=cell $(MACHDEP) $(INCLUDE)
LDFLAGS		:= $(MACHDEP) -Wl,--gc-sections -Wl,-Map,$(BUILD)/$(TARGET).map
DEPSDIR		:= $(CURDIR)/$(BUILD)

PYTHON_ICON	:= $(shell command -v python3 2>/dev/null || command -v python 2>/dev/null)

.PHONY: all release pkg clean

all: $(EBOOT) $(GAME_PKG) $(SFO_FILE) $(ICON_FILE)

release: all
pkg: $(GAME_PKG)

$(BUILD):
	@mkdir -p $@

$(BUILD)/%.o: $(SOURCES)/%.c | $(BUILD)
	@echo "  CC      $<"
	@$(CC) $(DEPSOPT) $(CFLAGS) -c $< -o $@

$(ELF): $(OFILES)
	@echo "  LD      $(notdir $@)"
	@$(LD) $(OFILES) -o $@ $(LDFLAGS) $(LIBPATHS) $(LIBS)

$(ICON_FILE): tools/make_icon.py
	@echo "  ICON    ICON0.PNG"
	@$(PYTHON_ICON) tools/make_icon.py $@

$(SFO_FILE): Makefile | $(BUILD)
	@echo "  SFO     PARAM.SFO"
	@$(SFO) --title "$(TITLE)" --appid "$(APPID)" -f $(SFOXML) $@

$(EBOOT): $(ELF)
	@echo "  EBOOT   EBOOT.BIN"
	@mkdir -p $(BUILD)/eboot
	@$(SELF_NPDRM) $(ELF) $(BUILD)/eboot/EBOOT.BIN $(CONTENTID) > $(BUILD)/eboot/make_self.log
	@cp $(BUILD)/eboot/EBOOT.BIN $@

$(GAME_PKG): $(EBOOT) $(SFO_FILE) $(ICON_FILE)
	@echo "  PKG     GAME.pkg"
	@rm -rf $(PKG_TREE)
	@mkdir -p $(PKG_TREE)/USRDIR
	@cp $(EBOOT) $(PKG_TREE)/USRDIR/EBOOT.BIN
	@cp $(SFO_FILE) $(PKG_TREE)/PARAM.SFO
	@cp $(ICON_FILE) $(PKG_TREE)/ICON0.PNG
	@$(PKG) --contentid $(CONTENTID) $(PKG_TREE)/ $@ > $(BUILD)/pkg_build.log
	@$(PACKAGE_FINALIZE) $@
	@test -s $@

clean:
	@echo "  CLEAN"
	@rm -rf $(BUILD) $(ELF) $(EBOOT) $(GAME_PKG) $(SFO_FILE) $(ICON_FILE) $(OUTPUT).self $(OUTPUT).fake.self

-include $(DEPS)
