# `make` compila la ROM con BlocksDS in Docker, `make test` prova la logica sul PC.
IMAGE := skylyrac/blocksds:slim-latest
CORE  := /opt/wonderful/thirdparty/blocksds/core
RUN   := docker run --rm -u $$(id -u):$$(id -g) -v "$(CURDIR)":/work -w /work $(IMAGE)
NAME  := remote-access
DEFINES :=
HEADER := -h 0x200 -uc 0 -pass

.PHONY: rom test replay clean
# Le R4 vecchie restano su "Loading" con le ROM BlocksDS standard: servono header
# solo DS da 0x200, avvio PassMe e ARM7 in IWRAM (arm7/). Non cambiarli senza
# una prova sulla console: gli emulatori accettano entrambi i formati.
rom: build/arm7.elf
	$(RUN) make -f $(CORE)/sys/default_makefiles/rom_arm9/Makefile BLOCKSDS=$(CORE) \
	  NAME=$(NAME) ARM7ELF=build/arm7.elf NDSTOOL_ARGS="$(HEADER)" DEFINES="$(DEFINES)" \
	  GAME_TITLE="Remote Access" GAME_SUBTITLE="Trenta firewall" GAME_AUTHOR=homebrew

build/arm7.elf: $(wildcard arm7/source/*) arm7/iwram.ld arm7/iwram.specs arm7/Makefile.generic
	mkdir -p build
	docker run --rm -u $$(id -u):$$(id -g) -v "$(CURDIR)":/work -w /work/arm7 $(IMAGE) \
	  make -f Makefile.generic BLOCKSDS=$(CORE) NAME=minimal
	mv arm7/arm7_minimal.elf $@

HOST := gcc -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -Isource

# Fisica, HUD e un bot che completa ogni settore. `make replay` ripete le partite nella ROM vera.
# Le prove sono indipendenti: "make -j8 test" le esegue insieme.
LOGIC := source/game.c source/levels.c source/physics.c
TESTS := physics rules shapes levels hud app music voices bot
test: $(TESTS:%=check-%)
check-physics: SRC = source/physics.c
check-music: SRC = source/music.c
check-rules check-shapes check-levels check-bot: SRC = $(LOGIC)
check-voices: SRC = $(LOGIC) source/app.c source/save.c source/hud.c source/lang.c source/music.c source/voices.c
check-hud check-app: SRC = $(LOGIC) source/app.c source/save.c source/hud.c source/lang.c source/music.c
check-%:
	@mkdir -p build
	$(HOST) $(SRC) $(if $(filter bot,$*),tests/bot.c,tests/test_$*.c) -lm -o build/$(if $(filter bot,$*),bot,test_$*)
	./build/$(if $(filter bot,$*),bot,test_$*)
.PHONY: test


replay: test
	tests/emulator/run.sh
	tests/emulator/save.sh

clean:
	rm -rf build arm7/build $(NAME).nds
