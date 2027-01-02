# make          Kraken and the backup tool, one file for both boards
# make test     runs that image on both simulated boards
$(shell mkdir -p build)
CC = clang
CFLAGS = --target=armv6m-none-eabi -mcpu=cortex-m0 -mthumb -Oz -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -Wall -Wextra -Wno-missing-field-initializers -Werror -std=gnu11
SRC = src/start.c src/main.c src/board.c src/gfx.c src/ui.c src/gps.c src/assets.c src/rf.c src/dcs.c src/radio.c src/store_radio.c src/link.c src/angle.c src/atlas.c src/storm.c src/orbit.c src/guard.c src/fm.c
DEP = $(SRC) $(wildcard src/*.h src/*.inc) kraken.ld
all: build/kraken.bin build/backup.bin
build/kraken.elf: $(DEP)
	$(CC) $(CFLAGS) $(EXTRA) -nostdlib -fuse-ld=lld -Wl,--gc-sections -T kraken.ld $(SRC) -o $@
build/backup.elf: backup/backup.c backup/backup.ld
	$(CC) $(CFLAGS) -Oz -nostdlib -fuse-ld=lld -Wl,--gc-sections -T backup/backup.ld backup/backup.c -o $@
build/%.bin: build/%.elf
	llvm-objcopy -O binary $< $@
build/radio: sim/radio.c src/dcs.c
	gcc -O2 -Wall -Wextra -Wno-missing-field-initializers -Isrc -ffunction-sections -Wl,--gc-sections -o $@ sim/radio.c src/dcs.c -lm
build/names: sim/names.c $(DEP)
	gcc -O2 -Wall -Wextra -Isrc -o $@ sim/names.c src/ui.c src/gps.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c
build/gps_unit: sim/gps_unit.c $(DEP)
	gcc -Wno-missing-field-initializers -O2 -g -fsanitize=address,undefined -Wall -Wextra -Isrc -o $@ sim/gps_unit.c src/gps.c src/ui.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c
build/keys: sim/keys.c build/sim/atlas.bin $(DEP)
	gcc -Wno-missing-field-initializers -O2 -g -fsanitize=address,undefined -Wall -Wextra -Isrc -o $@ sim/keys.c src/ui.c src/gps.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c src/store_demo.c
build/keys-k5: sim/keys.c build/sim/atlas.bin $(DEP)
	gcc -Wno-missing-field-initializers -DK5PLUS -DKRAKEN_WEB -O2 -g -fsanitize=address,undefined -Wall -Wextra -Isrc -o $@ sim/keys.c src/ui.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c src/store_demo.c
build/readback: sim/readback.c src/store_radio.c src/angle.c
	gcc -O2 -Wall -Wextra -Wno-missing-field-initializers -fsanitize=address,undefined -Isrc -o $@ sim/readback.c src/store_radio.c src/angle.c
build/kraken.wasm: web/web.c $(DEP)
	clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Isrc -Wl,--no-entry -Wl,-z,stack-size=16384 -o $@ web/web.c src/ui.c src/gps.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c
build/k5plus.wasm: web/web.c $(DEP)
	clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -DK5PLUS -DKRAKEN_WEB -Isrc -Wl,--no-entry -Wl,-z,stack-size=16384 -o $@ web/web.c src/ui.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c
build/lookup: sim/lookup.c src/angle.c src/atlas.c src/storm.c
	gcc -O2 -g -fsanitize=address,undefined -Wall -Wextra -Isrc -o $@ $^ -lm
build/orbit: sim/orbit.c sim/orbit_make.js site/orbit.js src/orbit.c src/angle.c
	mkdir -p build/sim
	node sim/orbit_make.js
	gcc -O2 -g -include stdlib.h -Wall -Wextra -Isrc -o $@ sim/orbit.c src/orbit.c src/angle.c -lm
build/sim/atlas.bin: sim/atlas_make.js site/orbit.js site/atlas.js site/data/counties.bin
	mkdir -p build/sim
	node sim/atlas_make.js $@
site: build/kraken.bin build/backup.bin build/kraken.wasm build/k5plus.bin build/k5plus-art.bin build/k5plus.wasm
	python3 site/build.py
test: build/orbit build/lookup build/sim/atlas.bin build/k5plus.bin build/k5plus-art.bin build/gps_unit build/readback build/keys build/radio build/kraken.bin build/backup.bin
	build/orbit
	build/lookup
	build/keys
	build/gps_unit
	python3 sim/run.py
	build/readback build/sim/memory.bin settings
	python3 sim/cable.py
	python3 sim/missed.py
	python3 sim/gps.py
	python3 sim/transmit.py
	python3 sim/backup.py
	python3 sim/battery.py
	python3 sim/scope.py
	python3 sim/tune.py
	python3 sim/quick.py
	python3 sim/storm.py
	python3 sim/near.py
	python3 sim/light.py
	python3 sim/sats.py
	python3 sim/side.py
	python3 sim/places.py
	python3 sim/scan.py
test-k5: build/keys-k5 build/orbit build/radio build/kraken.bin build/sim/atlas.bin build/k5plus.bin build/k5plus-art.bin
	build/keys-k5
	node sim/places_row.js
	python3 sim/hold.py
	python3 sim/k5.py
	python3 sim/extra.py
clean:
	rm -rf build && mkdir build
# make site     the installer page, with whatever was just built
.PHONY: site all test test-k5 clean

# ---- the UV-K5 Plus: the same Kraken on another board; its lettering goes in the memory chip ----
# its processor is a Cortex-M4, which runs Cortex-M0 code too: so the simulator can run the very same file
K5FLAGS = --target=armv6m-none-eabi -mcpu=cortex-m0 -mthumb -Oz -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -Wall -Wextra -Wno-missing-field-initializers -Werror -std=gnu11 -DK5PLUS -Isrc
# every source counts: the words on the screens are in that chip too, and they move when any of them changes
ART_ID = 0x$(shell cat $(sort $(DEP)) k5plus/board.c k5plus/k5plus.ld Makefile | sha256sum | cut -c1-8)u
K5FLAGS += -DART_ID=$(ART_ID)
K5SRC = $(filter-out src/board.c src/gps.c,$(SRC)) k5plus/board.c
build/k5plus.elf: $(DEP) k5plus/board.c k5plus/k5plus.ld Makefile
	$(CC) $(K5FLAGS) $(EXTRA) -nostdlib -fuse-ld=lld -Wl,--gc-sections -T k5plus/k5plus.ld $(K5SRC) -o $@
build/k5plus.bin: build/k5plus.elf
	llvm-objcopy -O binary -R .art $< $@
build/k5plus-art.bin: build/k5plus.elf
	llvm-objcopy -O binary -j .art $< $@

# ---- the UV-22 (UV22NRF board): the UV-K5 Plus version's processor, screen and memory chip, on other pins ----
U22FLAGS = $(filter-out -DART_ID=%,$(K5FLAGS)) -DUV22 "-DART_ID=($(ART_ID)^0x22u)"
build/uv22.elf: $(DEP) k5plus/board.c k5plus/k5plus.ld Makefile
	$(CC) $(U22FLAGS) $(EXTRA) -nostdlib -fuse-ld=lld -Wl,--gc-sections -T k5plus/k5plus.ld $(K5SRC) -o $@
build/uv22.bin: build/uv22.elf
	llvm-objcopy -O binary -R .art $< $@
build/uv22-art.bin: build/uv22.elf
	llvm-objcopy -O binary -j .art $< $@
build/uv22.wasm: web/web.c $(DEP)
	clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -DK5PLUS -DUV22 -DKRAKEN_WEB -Isrc -Wl,--no-entry -Wl,-z,stack-size=16384 -o $@ web/web.c src/ui.c src/dcs.c src/gfx.c src/assets.c src/angle.c src/atlas.c src/storm.c src/orbit.c
test-uv22: build/orbit build/radio build/sim/atlas.bin build/uv22.bin build/uv22-art.bin
	UV22=1 python3 sim/k5.py
build/uv22-backup.elf: backup/backup.c backup/backup.ld
	$(CC) $(CFLAGS) -DUV22 -nostdlib -fuse-ld=lld -Wl,--gc-sections -T backup/backup.ld backup/backup.c -o $@
