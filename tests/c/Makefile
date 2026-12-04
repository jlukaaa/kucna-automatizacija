CC ?= gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O0 -g -fsanitize=address,undefined -I../../common/lib -I.
BUILD := build
TESTS := test_sensor_math

.PHONY: test clean

test: $(addprefix $(BUILD)/,$(TESTS))
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done

$(BUILD)/test_sensor_math: test_sensor_math.c ../../common/lib/sensor_math.c minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_sensor_math.c ../../common/lib/sensor_math.c -o $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)
