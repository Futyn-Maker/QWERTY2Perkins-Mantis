# Builds qwerty2perkins.so for the Mantis Q40: ARM hard float, the reader's glibc 2.26.
CROSS = arm-linux-gnueabihf-
CC = $(CROSS)gcc
READELF = $(CROSS)readelf
HOSTCC = cc
BREADPKG = breadpkg
BUILD = build

ARMFLAGS = -mcpu=cortex-a5 -mfpu=vfpv3-d16 -mfloat-abi=hard -fno-tree-vectorize \
           -D_TIME_BITS=32 -D_FILE_OFFSET_BITS=32
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Werror
LIBFLAGS = -fPIC -fvisibility=hidden -funwind-tables -fno-stack-protector -U_FORTIFY_SOURCE
LDFLAGS = -shared -Wl,-z,defs -Wl,-z,now -Wl,-z,relro

LIBRARY = $(BUILD)/qwerty2perkins.so
SOURCES = src/qwerty2perkins.c src/keys.c src/sha256.c
HEADERS = src/keys.h src/sha256.h src/terminal.h
EXPORTS = _ZN9Container5onKeyERKN4Keys5EventE poll
NEEDED = libc.so.6 libdl.so.2 libgcc_s.so.1
VERSIONS = GLIBC_2.26 GCC_3.5

.PHONY: all test package clean
.DELETE_ON_ERROR:

all: $(LIBRARY)

$(BUILD)/imports/libdl.so.2: compat/libdl.c compat/libdl.map
	@mkdir -p $(@D)
	$(CC) $(ARMFLAGS) -shared -nostdlib -fPIC -Wl,-soname,libdl.so.2 \
	    -Wl,--version-script=compat/libdl.map $< -o $@

# The library may need only libraries the reader has, at versions it has, and may only
# replace Container::onKey and poll.
$(LIBRARY): $(SOURCES) $(HEADERS) $(BUILD)/imports/libdl.so.2
	$(CC) $(CFLAGS) $(ARMFLAGS) $(LIBFLAGS) $(SOURCES) -o $@ $(LDFLAGS) \
	    -L$(BUILD)/imports -Wl,--no-as-needed -l:libdl.so.2 -Wl,--as-needed
	@needed=$$($(READELF) -d $@ | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | sort | tr '\n' ' '); \
	if [ "$$needed" != "$(NEEDED) " ]; then echo "$@ needs $$needed" >&2; exit 1; fi
	@for version in $$($(READELF) -W -V $@ | sed -n 's/.*Name: \([A-Z]*_[0-9.]*\) .*/\1/p' | sort -u); do \
	    limit=$$(printf '%s\n' $(VERSIONS) | grep "^$${version%%_*}_"); \
	    newest=$$(printf '%s\n' $$version $$limit | sort -V | tail -n 1); \
	    if [ -z "$$limit" ] || [ "$$newest" != "$$limit" ]; then echo "$@ needs $$version" >&2; exit 1; fi; \
	done
	@exports=$$($(READELF) -W --dyn-syms $@ | awk '$$5 == "GLOBAL" && $$7 != "UND" { print $$8 }' | LC_ALL=C sort | tr '\n' ' '); \
	if [ "$$exports" != "$(sort $(EXPORTS)) " ]; then echo "$@ exports $$exports" >&2; exit 1; fi

$(BUILD)/test-keys: tests/test_keys.c src/keys.c src/keys.h
	@mkdir -p $(@D)
	$(HOSTCC) $(CFLAGS) -Isrc tests/test_keys.c src/keys.c -o $@

$(BUILD)/test-sha256: tests/test_sha256.c src/sha256.c src/sha256.h
	@mkdir -p $(@D)
	$(HOSTCC) $(CFLAGS) -Isrc tests/test_sha256.c src/sha256.c -o $@

test: $(BUILD)/test-keys $(BUILD)/test-sha256
	$(BUILD)/test-keys
	$(BUILD)/test-sha256

package:
	BREADPKG_TARGETS=package/targets.json $(BREADPKG) build package

clean:
	rm -rf $(BUILD) package/dist
