# Build the PS5 payload (ps5-payload-sdk)
#   export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
#   make             -> rdr2-ps5-port.elf
#   make send PS5_HOST=192.168.x.x       -> push the RDR2 one to elfldr (port 9021)
PS5_HOST ?= ps5
PS5_PORT ?= 9021

ifeq ($(PS5_PAYLOAD_SDK),)
    ifneq ($(MAKECMDGOALS),clean)
        $(error PS5_PAYLOAD_SDK is undefined)
    endif
else
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif

# A payload ends before main, without a word, on a firmware its SDK doesn't know. v0.50
# stops at 14.22; the Dockerfile has one that knows 14.42. check_payload.py looks at the result.
ELF := rdr2-ps5-port.elf

CFLAGS := -Wall -Wextra -Werror -Os -I. -Wl,--strip-debug

all: rdr2

# the part that runs inside the game, as bytes
LLVM_BIN := $(shell $(LLVM_CONFIG) --bindir 2>/dev/null)
HOST_CLANG ?= $(LLVM_BIN)/clang
HOST_LLD ?= $(or $(wildcard $(LLVM_BIN)/ld.lld),ld.lld)
core_image.h: $(wildcard ../core/*) ../tools/embed_core.py
	python3 ../tools/embed_core.py $(HOST_CLANG) $(HOST_LLD) $@

# the memory for the full 4K picture; kept with the source
room_image.h: ../core/room.c ../core/room.ld
	python3 ../tools/embed_core.py --room $(HOST_CLANG) $(HOST_LLD) $@

# for the home screen's list of tiles (shelf.h)
SQLITE := ../launcher/build/sqlite
$(SQLITE)/sqlite3.c:
	../tools/get_deps.sh sqlite
sqlite3.o: $(SQLITE)/sqlite3.c Makefile
	$(CC) -Os -w -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION -DSQLITE_OMIT_DEPRECATED -DSQLITE_DQS=0 \
	  -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_TEMP_STORE=3 -c -o $@ $<

rdr2: core_image.h room_image.h sqlite3.o
	$(CC) $(CFLAGS) -I$(SQLITE) -o "$(ELF)" rdr2-60fps.c ptwalk.c sqlite3.o -lSceSystemService -lSceUserService
	python3 ../tools/check_payload.py "$(ELF)" || { rm -f "$(ELF)"; exit 1; }

send: rdr2
	$(PS5_DEPLOY) -h $(PS5_HOST) -p $(PS5_PORT) "$(ELF)"

clean:
	rm -f "$(ELF)" core_image.h sqlite3.o

.PHONY: all rdr2 send clean
