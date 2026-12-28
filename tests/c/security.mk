# Standalone host test entry point; does not replace the repository Makefile.
CC ?= cc
SECURITY_LIB := ../../common/lib
SECURITY_BUILD := .security-build
SECURITY_TESTS := $(addprefix $(SECURITY_BUILD)/,test_motion test_keypad test_nfc_tag)
.PHONY: all test clean
all: test
test: $(SECURITY_TESTS)
	@set -e; for t in $(SECURITY_TESTS); do ./$$t; done
$(SECURITY_BUILD)/test_%: test_%.c $(SECURITY_LIB)/%.c $(SECURITY_LIB)/%.h
	@mkdir -p $(SECURITY_BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c99 -Wall -Wextra -Werror -I$(SECURITY_LIB) $< $(SECURITY_LIB)/$*.c $(LDFLAGS) -o $@
clean:
	rm -rf $(SECURITY_BUILD)
