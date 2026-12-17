/*
 * Power: turning the watch off, restarting with a recorded cause, and putting
 * parts JMC OS does not use yet into their lowest-power state.
 *
 * The SPI flash and the accelerometer each sit on their own pins, which the
 * Espruino firmware bit-bangs too. Both keep whatever state the last firmware
 * left them in, because nothing cuts their power when the nRF52 resets: after
 * Espruino, the accelerometer is usually still sampling.
 */
#include "power.h"

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/sys/reboot.h>

#include <hal/nrf_gpio.h>
#include <nrfx.h>

#include "early_init.h"

#define USER_NODE DT_PATH(zephyr_user)
#define PIN(prop) NRF_DT_GPIOS_TO_PSEL(USER_NODE, prop)
#define BUTTON_PIN NRF_DT_GPIOS_TO_PSEL(DT_ALIAS(sw0), gpios)
#define CHARGE_PIN PIN(charging_gpios)

static char flash_status[24] = "Not tried";
static const char *accel_status = "Not tried";

/* ---- SPI flash, mode 0, MSB first ---------------------------------------- */

#define F_CS PIN(flash_cs_gpios)
#define F_SCK PIN(flash_sck_gpios)
#define F_MOSI PIN(flash_mosi_gpios)
#define F_MISO PIN(flash_miso_gpios)

static void flash_io(const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx)
{
	nrf_gpio_pin_clear(F_CS);
	for (size_t i = 0; i < ntx; i++) {
		for (int b = 7; b >= 0; b--) {
			nrf_gpio_pin_write(F_MOSI, (tx[i] >> b) & 1);
			k_busy_wait(1);
			nrf_gpio_pin_set(F_SCK);
			k_busy_wait(1);
			nrf_gpio_pin_clear(F_SCK);
		}
	}
	for (size_t i = 0; i < nrx; i++) {
		uint8_t v = 0;

		for (int b = 7; b >= 0; b--) {
			nrf_gpio_pin_set(F_SCK);
			k_busy_wait(1);
			v = (uint8_t)(v << 1 | nrf_gpio_pin_read(F_MISO));
			nrf_gpio_pin_clear(F_SCK);
			k_busy_wait(1);
		}
		rx[i] = v;
	}
	nrf_gpio_pin_set(F_CS);
	k_busy_wait(1);
}

static void hex2(char *p, uint8_t v)
{
	static const char h[] = "0123456789ABCDEF";

	p[0] = h[v >> 4];
	p[1] = h[v & 15];
}

/*
 * Wake the flash (it may already be in deep power-down), read its JEDEC ID as
 * a health check, then send it to deep power-down: about 1 uA instead of tens
 * in standby. Espruino's bootloader wakes it again with 0xAB before it looks
 * for firmware updates, so this does not get in the bootloader's way.
 */
static void flash_sleep(void)
{
	static const uint8_t wake = 0xAB, rdid = 0x9F, dpd = 0xB9;
	uint8_t id[3];

	nrf_gpio_pin_set(F_CS);
	nrf_gpio_cfg_output(F_CS);
	nrf_gpio_pin_clear(F_SCK);
	nrf_gpio_cfg_output(F_SCK);
	nrf_gpio_pin_clear(F_MOSI);
	nrf_gpio_cfg_output(F_MOSI);
	nrf_gpio_cfg_input(F_MISO, NRF_GPIO_PIN_NOPULL);
	k_busy_wait(10);

	flash_io(&wake, 1, NULL, 0);
	k_busy_wait(50); /* tRES1: 20 us on the slowest common parts */
	flash_io(&rdid, 1, id, 3);
	flash_io(&dpd, 1, NULL, 0);
	k_busy_wait(10);

	/* MISO floats in deep power-down: disconnect its input buffer. */
	nrf_gpio_cfg_default(F_MISO);

	if ((id[0] == 0x00 && id[1] == 0x00) || (id[0] == 0xFF && id[1] == 0xFF)) {
		snprintk(flash_status, sizeof(flash_status), "No reply");
	} else {
		char *p = flash_status;

		memcpy(p, "Asleep \xc2\xb7 ", 10);
		p += 10;
		hex2(p, id[0]);
		hex2(p + 2, id[1]);
		hex2(p + 4, id[2]);
		p[6] = 0;
	}
}

/* ---- KX023 accelerometer, bit-banged I2C at about 100 kHz ---------------- */

#define A_SCL PIN(accel_scl_gpios)
#define A_SDA PIN(accel_sda_gpios)
#define ACCEL_ADDR 0x1E
#define KX023_CNTL1 0x18
#define KX023_STANDBY 0x0A /* PC1 = 0; the value Espruino writes to turn it off */

static void od_pin(uint32_t pin)
{
	nrf_gpio_pin_set(pin); /* released: the pull-up holds the line high */
	nrf_gpio_cfg(pin, NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT,
		     NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_S0D1, NRF_GPIO_PIN_NOSENSE);
}

static void i2c_wait(void)
{
	k_busy_wait(5);
}

static bool i2c_byte(uint8_t v)
{
	bool ack;

	for (int b = 7; b >= 0; b--) {
		nrf_gpio_pin_write(A_SDA, (v >> b) & 1);
		i2c_wait();
		nrf_gpio_pin_set(A_SCL);
		i2c_wait();
		nrf_gpio_pin_clear(A_SCL);
	}
	nrf_gpio_pin_set(A_SDA);
	i2c_wait();
	nrf_gpio_pin_set(A_SCL);
	i2c_wait();
	ack = nrf_gpio_pin_read(A_SDA) == 0;
	nrf_gpio_pin_clear(A_SCL);
	i2c_wait();
	return ack;
}

static bool i2c_write_reg(uint8_t addr, uint8_t reg, uint8_t val)
{
	bool ok;

	/* start */
	nrf_gpio_pin_set(A_SDA);
	nrf_gpio_pin_set(A_SCL);
	i2c_wait();
	nrf_gpio_pin_clear(A_SDA);
	i2c_wait();
	nrf_gpio_pin_clear(A_SCL);
	i2c_wait();

	ok = i2c_byte((uint8_t)(addr << 1)) && i2c_byte(reg) && i2c_byte(val);

	/* stop */
	nrf_gpio_pin_clear(A_SDA);
	i2c_wait();
	nrf_gpio_pin_set(A_SCL);
	i2c_wait();
	nrf_gpio_pin_set(A_SDA);
	i2c_wait();
	return ok;
}

static void accel_standby(void)
{
	od_pin(A_SCL);
	od_pin(A_SDA);
	k_busy_wait(20);
	accel_status = i2c_write_reg(ACCEL_ADDR, KX023_CNTL1, KX023_STANDBY) ? "Standby"
									     : "No reply";
}

/* ---- public --------------------------------------------------------------- */

void power_sleep_unused(void)
{
	flash_sleep();
	accel_standby();
}

const char *power_flash_status(void)
{
	return flash_status;
}

const char *power_accel_status(void)
{
	return accel_status;
}

FUNC_NORETURN void power_restart(enum jmc_restart why)
{
	jmc_set_restart_marker(why);
	/*
	 * The watchdog keeps running through a soft reset, and the bootloader
	 * does not feed it while its update-mode bar fills (about 0.5 s + 2.6 s
	 * after it starts). Feed it now so that all happens within one 5 s period.
	 */
	jmc_wdt_feed_hw();
	sys_reboot(SYS_REBOOT_COLD);
}

FUNC_NORETURN void power_off(void)
{
	jmc_set_restart_marker(JMC_RST_OFF);

	/*
	 * Only the button may wake the chip. Plugging in the charger would wake
	 * it too (its pin is edge-sensed while running), and the bootloader
	 * would only switch it off again, so stop sensing that pin.
	 */
	nrf_gpio_cfg_sense_set(CHARGE_PIN, NRF_GPIO_PIN_NOSENSE);
	nrf_gpio_cfg_sense_set(BUTTON_PIN, NRF_GPIO_PIN_SENSE_LOW);
	NRF_P0->LATCH = NRF_P0->LATCH;
	NRF_P1->LATCH = NRF_P1->LATCH;

	sys_poweroff();
}

/*
 * A fault or kernel panic. Zephyr's default handler halts, and the watchdog
 * would then reset the chip, which wipes the restart marker. A soft reset
 * keeps it, so the next boot can say what happened.
 */
void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	ARG_UNUSED(reason);
	ARG_UNUSED(esf);
	power_restart(JMC_RST_FAULT);
}
