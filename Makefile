# `make` compila la ROM con BlocksDS in Docker, `make test` prova la logica sul PC.
IMAGE := skylyrac/blocksds:slim-latest
CORE  := /opt/wonderful/thirdparty/blocksds/core
RUN   := docker run --rm -u $$(id -u):$$(id -g) -v "$(CURDIR)":/work -w /work $(IMAGE)
NAME  := prototipo
DEFINES :=

.PHONY: rom test replay clean
# Le R4 vecchie restano su "Loading" con le ROM BlocksDS standard: servono header
# solo DS da 0x200, avvio PassMe e ARM7 in IWRAM (arm7/). Non cambiarli senza
# una prova sulla console: gli emulatori accettano entrambi i formati.
rom: build/arm7.elf
	$(RUN) make -f $(CORE)/sys/default_makefiles/rom_arm9/Makefile BLOCKSDS=$(CORE) \
	  NAME=$(NAME) ARM7ELF=build/arm7.elf NDSTOOL_ARGS="-h 0x200 -uc 0 -pass" DEFINES="$(DEFINES)" \
	  GAME_TITLE="Prototipo" GAME_SUBTITLE="Barra di gomma" GAME_AUTHOR=homebrew

build/arm7.elf: $(wildcard arm7/source/*) arm7/iwram.ld arm7/iwram.specs arm7/Makefile.generic
	mkdir -p build
	docker run --rm -u $$(id -u):$$(id -g) -v "$(CURDIR)":/work -w /work/arm7 $(IMAGE) \
	  make -f Makefile.generic BLOCKSDS=$(CORE) NAME=minimal
	mv arm7/arm7_minimal.elf $@

HOST := gcc -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -Isource

# Fisica, HUD e un bot che completa ogni settore. `make replay` ripete le partite nella ROM vera.
test:
	mkdir -p build
	$(HOST) source/physics.c tests/test_physics.c -o build/test_physics
	$(HOST) source/game.c source/levels.c source/physics.c source/hud.c tests/test_hud.c -o build/test_hud
	$(HOST) source/game.c source/levels.c source/physics.c tests/bot.c -o build/bot
	$(HOST) source/game.c source/levels.c source/physics.c tests/test_rules.c -o build/test_rules
	./build/test_rules
	./build/test_physics
	./build/test_hud
	./build/bot

replay: test
	tests/emulator/run.sh

clean:
	rm -rf build arm7/build $(NAME).nds
