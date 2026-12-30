CC ?= gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -O0 -g -fsanitize=address,undefined -I../../common/lib -I.
BUILD := build
TESTS := test_sensor_math test_dali_frame test_hex_util test_pwm_util test_zb_frame test_amr_current test_tft_ui test_thermostat test_scene test_touch_cal test_touch_flow test_rs485_frame test_dali_rx test_dali_ctrl

.PHONY: test clean

test: $(addprefix $(BUILD)/,$(TESTS))
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done

$(BUILD)/test_sensor_math: test_sensor_math.c ../../common/lib/sensor_math.c minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_sensor_math.c ../../common/lib/sensor_math.c -o $@

$(BUILD)/test_dali_frame: test_dali_frame.c ../../common/lib/dali_frame.c ../../common/lib/dali_frame.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_dali_frame.c ../../common/lib/dali_frame.c -o $@

$(BUILD)/test_hex_util: test_hex_util.c ../../common/lib/hex_util.c ../../common/lib/hex_util.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_hex_util.c ../../common/lib/hex_util.c -o $@

$(BUILD)/test_pwm_util: test_pwm_util.c ../../common/lib/pwm_util.c ../../common/lib/pwm_util.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_pwm_util.c ../../common/lib/pwm_util.c -o $@

$(BUILD)/test_zb_frame: test_zb_frame.c ../../common/lib/zb_frame.c ../../common/lib/zb_frame.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_zb_frame.c ../../common/lib/zb_frame.c -o $@

$(BUILD)/test_amr_current: test_amr_current.c ../../common/lib/amr_current.c ../../common/lib/amr_current.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_amr_current.c ../../common/lib/amr_current.c -o $@

$(BUILD)/test_tft_ui: test_tft_ui.c ../../common/lib/tft_ui.c ../../common/lib/tft_ui.h ../../common/lib/scene.c ../../common/lib/scene.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_tft_ui.c ../../common/lib/tft_ui.c ../../common/lib/scene.c -o $@

$(BUILD)/test_thermostat: test_thermostat.c ../../common/lib/thermostat.c ../../common/lib/thermostat.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_thermostat.c ../../common/lib/thermostat.c -o $@

$(BUILD)/test_scene: test_scene.c ../../common/lib/scene.c ../../common/lib/scene.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_scene.c ../../common/lib/scene.c -o $@

$(BUILD)/test_touch_cal: test_touch_cal.c ../../common/lib/touch_cal.c ../../common/lib/touch_cal.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_touch_cal.c ../../common/lib/touch_cal.c -o $@

$(BUILD)/test_touch_flow: test_touch_flow.c ../../common/lib/touch_flow.c ../../common/lib/touch_flow.h ../../common/lib/touch_cal.c ../../common/lib/tft_ui.c ../../common/lib/scene.c minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_touch_flow.c ../../common/lib/touch_flow.c ../../common/lib/touch_cal.c ../../common/lib/tft_ui.c ../../common/lib/scene.c -o $@

$(BUILD)/test_rs485_frame: test_rs485_frame.c ../../common/lib/rs485_frame.c ../../common/lib/rs485_frame.h minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_rs485_frame.c ../../common/lib/rs485_frame.c -o $@

$(BUILD)/test_dali_rx: test_dali_rx.c ../../common/lib/dali_rx.c ../../common/lib/dali_rx.h ../../common/lib/dali_frame.c minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_dali_rx.c ../../common/lib/dali_rx.c ../../common/lib/dali_frame.c -o $@

$(BUILD)/test_dali_ctrl: test_dali_ctrl.c ../../common/lib/dali_ctrl.c ../../common/lib/dali_ctrl.h ../../common/lib/dali_frame.c minitest.h | $(BUILD)
	$(CC) $(CFLAGS) test_dali_ctrl.c ../../common/lib/dali_ctrl.c ../../common/lib/dali_frame.c -o $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)
