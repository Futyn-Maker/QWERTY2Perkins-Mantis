HOSTCC = cc
BUILD = build

CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Werror

.PHONY: test clean
.DELETE_ON_ERROR:

$(BUILD)/test-keys: tests/test_keys.c src/keys.c src/keys.h
	@mkdir -p $(@D)
	$(HOSTCC) $(CFLAGS) -Isrc tests/test_keys.c src/keys.c -o $@

$(BUILD)/test-sha256: tests/test_sha256.c src/sha256.c src/sha256.h
	@mkdir -p $(@D)
	$(HOSTCC) $(CFLAGS) -Isrc tests/test_sha256.c src/sha256.c -o $@

test: $(BUILD)/test-keys $(BUILD)/test-sha256
	$(BUILD)/test-keys
	$(BUILD)/test-sha256

clean:
	rm -rf $(BUILD)
