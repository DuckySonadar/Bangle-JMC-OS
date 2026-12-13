/*
 * Side button, backlight, vibration motor, battery and charger, and the touch
 * controller (which JMC OS only puts to sleep so far).
 */
#include "hw.h"

#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>

#include "lcd.h"

#define USER_NODE DT_PATH(zephyr_user)
#define DEBOUNCE_MS 30
#define SHORT_PRESS_MAX_MS 1000

static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);
static const struct gpio_dt_spec backlight = GPIO_DT_SPEC_GET(DT_ALIAS(backlight), gpios);
static const struct gpio_dt_spec vibe = GPIO_DT_SPEC_GET(DT_ALIAS(vibe), gpios);
static const struct gpio_dt_spec charging = GPIO_DT_SPEC_GET(USER_NODE, charging_gpios);
static const struct gpio_dt_spec touch_rst = GPIO_DT_SPEC_GET(USER_NODE, touch_reset_gpios);
static const struct adc_dt_spec batt = ADC_DT_SPEC_GET_BY_IDX(USER_NODE, 0);
static const struct device *const touch_bus = DEVICE_DT_GET(DT_BUS(DT_NODELABEL(touch)));
#define TOUCH_ADDR DT_REG_ADDR(DT_NODELABEL(touch))

static struct gpio_callback button_cb;
static struct gpio_callback charging_cb;
static struct k_sem *ui_wake;
static atomic_t presses_pending;
static atomic_t long_pending;
static uint32_t pressed_at;
static bool was_down;
static bool boot_hold; /* still held from power-on: its release is not a press */
static bool down_at_start;
static const char *touch_status = "Not tried";

static struct k_work_delayable backlight_off_work;
static struct k_work_delayable vibe_off_work;

static void button_isr(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	uint32_t now = k_uptime_get_32();
	bool down = gpio_pin_get_dt(&button) > 0;

	ARG_UNUSED(port);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);

	if (down && !was_down) {
		pressed_at = now;
	} else if (!down && was_down) {
		uint32_t held = now - pressed_at;

		if (boot_hold) {
			boot_hold = false;
		} else if (held >= DEBOUNCE_MS && held < SHORT_PRESS_MAX_MS) {
			atomic_inc(&presses_pending);
		} else if (held >= HW_HOLD_MENU_MS && held < HW_HOLD_REBOOT_MS) {
			atomic_set(&long_pending, 1);
		}
	}
	was_down = down;
	k_sem_give(ui_wake);
}

bool hw_button_down(void)
{
	return gpio_pin_get_dt(&button) > 0;
}

uint32_t hw_button_held_ms(void)
{
	unsigned int key = irq_lock();
	bool counting = was_down && !boot_hold;
	uint32_t since = pressed_at;

	irq_unlock(key);
	if (!counting || !hw_button_down()) {
		return 0;
	}
	return k_uptime_get_32() - since;
}

bool hw_button_down_at_start(void)
{
	return down_at_start;
}

bool hw_button_holding(void)
{
	unsigned int key = irq_lock();
	bool counting = was_down && !boot_hold;

	irq_unlock(key);
	return counting && hw_button_down();
}

bool hw_button_take_long(void)
{
	return atomic_cas(&long_pending, 1, 0);
}

bool hw_button_take_press(void)
{
	atomic_val_t v;

	do {
		v = atomic_get(&presses_pending);
		if (v <= 0) {
			return false;
		}
	} while (!atomic_cas(&presses_pending, v, v - 1));
	return true;
}

static void charging_isr(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	ARG_UNUSED(port);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);
	k_sem_give(ui_wake);
}

static void backlight_off(struct k_work *w)
{
	ARG_UNUSED(w);
	gpio_pin_set_dt(&backlight, 0);
	lcd_set_fast_vcom(false);
}

void hw_backlight_for(uint32_t ms)
{
	gpio_pin_set_dt(&backlight, 1);
	lcd_set_fast_vcom(true);
	k_work_reschedule(&backlight_off_work, K_MSEC(ms));
}

static void vibe_off(struct k_work *w)
{
	ARG_UNUSED(w);
	gpio_pin_set_dt(&vibe, 0);
}

void hw_buzz(uint32_t ms)
{
	gpio_pin_set_dt(&vibe, 1);
	k_work_reschedule(&vibe_off_work, K_MSEC(ms));
}

void hw_outputs_off(void)
{
	k_work_cancel_delayable(&backlight_off_work);
	k_work_cancel_delayable(&vibe_off_work);
	gpio_pin_set_dt(&backlight, 0);
	gpio_pin_set_dt(&vibe, 0);
}

/*
 * Espruino's calibration: the ADC reads Vpin/VDD (gain 1/4 against VDD/4) and
 * a full 4.2 V battery reads 0.3144 of full scale. The percentage curve is
 * Espruino's too: 3.3-3.7 V is 0-10%, 3.7-3.95 V is 10-80%, above that 80-100%.
 */
void hw_battery(int *mv, int *pct)
{
	int16_t raw;
	int32_t sum = 0;
	struct adc_sequence seq = {.buffer = &raw, .buffer_size = sizeof(raw)};
	int p, v;

	*mv = -1;
	*pct = -1;
	if (adc_sequence_init_dt(&batt, &seq)) {
		return;
	}
	for (int i = 0; i < 4; i++) {
		if (adc_read_dt(&batt, &seq)) {
			return;
		}
		sum += raw < 0 ? 0 : raw;
	}
	/* mV = 4200 * (raw / 16384) / 0.3144, with raw averaged over 4 samples */
	v = (int)((sum * 42000LL) / (4LL * 51511LL));
	if (v >= 3950) {
		p = 80 + (v - 3950) * 20 / 250;
	} else if (v >= 3700) {
		p = 10 + (v - 3700) * 70 / 250;
	} else {
		p = (v - 3300) * 10 / 400;
	}
	*mv = v;
	*pct = p < 0 ? 0 : (p > 100 ? 100 : p);
}

bool hw_charging(void)
{
	return gpio_pin_get_dt(&charging) > 0;
}

const char *hw_touch_status(void)
{
	return touch_status;
}

/*
 * The CST816S scans (and draws current) after power-up. Reset it, give it time
 * to boot, then send it to deep sleep (register 0xE5 = 0x03), as Espruino does
 * when the watch locks. Only a reset wakes it, which a later milestone will do
 * when touch is used.
 */
static void touch_sleep(void)
{
	if (!device_is_ready(touch_bus) || !gpio_is_ready_dt(&touch_rst)) {
		touch_status = "No bus";
		return;
	}
	gpio_pin_configure_dt(&touch_rst, GPIO_OUTPUT_ACTIVE);
	k_msleep(2);
	gpio_pin_set_dt(&touch_rst, 0);
	k_msleep(60);
	touch_status = i2c_reg_write_byte(touch_bus, TOUCH_ADDR, 0xE5, 0x03) == 0 ? "Asleep"
										  : "No reply";
}

int hw_init(struct k_sem *wake)
{
	int err = 0;

	ui_wake = wake;
	k_work_init_delayable(&backlight_off_work, backlight_off);
	k_work_init_delayable(&vibe_off_work, vibe_off);

	err |= !gpio_is_ready_dt(&button) || !gpio_is_ready_dt(&backlight) ||
	       !gpio_is_ready_dt(&vibe) || !gpio_is_ready_dt(&charging);
	err |= gpio_pin_configure_dt(&backlight, GPIO_OUTPUT_INACTIVE);
	err |= gpio_pin_configure_dt(&vibe, GPIO_OUTPUT_INACTIVE);
	err |= gpio_pin_configure_dt(&charging, GPIO_INPUT);
	err |= gpio_pin_configure_dt(&button, GPIO_INPUT);
	/* Turning the watch on means holding the button through the bootloader. */
	was_down = hw_button_down();
	boot_hold = was_down;
	down_at_start = was_down;
	pressed_at = k_uptime_get_32();
	gpio_init_callback(&button_cb, button_isr, BIT(button.pin));
	err |= gpio_add_callback_dt(&button, &button_cb);
	err |= gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_BOTH);
	/* Charger in or out redraws the screen at once (edge-sensed, no GPIOTE channel). */
	gpio_init_callback(&charging_cb, charging_isr, BIT(charging.pin));
	err |= gpio_add_callback_dt(&charging, &charging_cb);
	err |= gpio_pin_interrupt_configure_dt(&charging, GPIO_INT_EDGE_BOTH);

	if (adc_is_ready_dt(&batt)) {
		err |= adc_channel_setup_dt(&batt);
	} else {
		err = 1;
	}
	touch_sleep();
	return err ? -EIO : 0;
}
