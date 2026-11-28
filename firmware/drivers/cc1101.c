#include "cc1101.h"

#include "board.h"
#include "cc1101_calc.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

static uint8_t chip_version;

/* ---- Chip select ----------------------------------------------------------
 * CSn is driven by hand rather than by the SPI peripheral, because the CC1101
 * needs something a plain SPI controller does not do: after CSn goes low we
 * must wait for the chip to pull MISO low before clocking anything.
 */

static bool wait_miso_low(void)
{
    /* Give up after 10 ms so a missing or miswired module cannot hang us. */
    absolute_time_t deadline = make_timeout_time_ms(10);
    while (gpio_get(PIN_RADIO_MISO)) {
        if (time_reached(deadline)) {
            return false;
        }
    }
    return true;
}

static void select_chip(void)
{
    gpio_put(PIN_RADIO_CSN, 0);
    wait_miso_low();
}

static void deselect_chip(void)
{
    gpio_put(PIN_RADIO_CSN, 1);
}

/* ---- Raw register access -------------------------------------------------- */

uint8_t cc1101_strobe(uint8_t strobe)
{
    uint8_t status = 0;
    select_chip();
    spi_write_read_blocking(RADIO_SPI, &strobe, &status, 1);
    deselect_chip();
    return status;
}

/* Every single-register transfer is two bytes: header out, then data. */
static uint8_t transfer(uint8_t header, uint8_t value)
{
    uint8_t tx[2] = {header, value};
    uint8_t rx[2] = {0, 0};
    select_chip();
    spi_write_read_blocking(RADIO_SPI, tx, rx, 2);
    deselect_chip();
    return rx[1];
}

uint8_t cc1101_read_reg(uint8_t addr)
{
    return transfer((uint8_t)(addr | CC1101_HEADER_READ), 0x00);
}

void cc1101_write_reg(uint8_t addr, uint8_t value)
{
    transfer(addr, value);
}

uint8_t cc1101_read_status(uint8_t addr)
{
    /* Status registers share addresses with the command strobes. The burst
     * bit is what tells the chip "I mean the register, not the command". */
    return transfer((uint8_t)(addr | CC1101_HEADER_READ | CC1101_HEADER_BURST), 0x00);
}

void cc1101_write_burst(uint8_t addr, const uint8_t *data, size_t len)
{
    uint8_t header = (uint8_t)(addr | CC1101_HEADER_BURST);
    select_chip();
    spi_write_blocking(RADIO_SPI, &header, 1);
    spi_write_blocking(RADIO_SPI, data, len);
    deselect_chip();
}

/* ---- Configuration ---------------------------------------------------------
 * The values below are the standard TI recommendations for OOK (SmartRF
 * Studio and design note DN022), adapted for asynchronous serial mode. They
 * assume a 26 MHz crystal. docs/06-how-it-works.md walks through the
 * interesting ones; the rest are "as the datasheet recommends".
 */

typedef struct {
    uint8_t addr;
    uint8_t value;
} reg_setting_t;

static const reg_setting_t ook_async_config[] = {
    /* GDO2 = 0x0D: "serial data output", the demodulated on/off signal. */
    {CC1101_IOCFG2, 0x0D},
    /* GDO1 shares a pin with MISO. 0x2E = high impedance, i.e. stay out of the way. */
    {CC1101_IOCFG1, 0x2E},
    /* GDO0 = 0x2E: high impedance. After reset the chip drives a clock out of
     * this pin; we need it to be an input so the Pico can drive TX data into it. */
    {CC1101_IOCFG0, 0x2E},

    /* 0x32 = asynchronous serial mode, no CRC, "infinite" packet length:
     * bypass the packet engine entirely and stay in RX/TX until told to stop. */
    {CC1101_PKTCTRL0, 0x32},
    {CC1101_PKTCTRL1, 0x00},
    /* ADC retention on; recommended for receive bandwidths up to 325 kHz. */
    {CC1101_FIFOTHR, 0x47},

    /* Intermediate frequency of about 152 kHz (26 MHz / 2^10 * 6). */
    {CC1101_FSCTRL1, 0x06},
    {CC1101_FSCTRL0, 0x00},

    /* Receive filter 325 kHz wide. Cheap remotes are tuned by a ceramic
     * resonator that can be 100 kHz off, so a wide filter finds them. The
     * price is more noise let in, i.e. shorter range - fine on a bench.
     * Low nibble 8 with MDMCFG3 = 0x93 gives a 10 kBaud data rate, which in
     * async mode sets how finely the chip samples the signal: 12.5 us steps. */
    {CC1101_MDMCFG4, 0x58},
    {CC1101_MDMCFG3, 0x93},
    /* 0x30 = ASK/OOK modulation, no preamble or sync word detection. */
    {CC1101_MDMCFG2, 0x30},
    {CC1101_MDMCFG1, 0x02},
    {CC1101_MDMCFG0, 0xF8},

    /* No "clear channel" check before transmitting; return to idle after. */
    {CC1101_MCSM1, 0x00},
    /* 0x18 = calibrate the frequency synthesizer every time we go from idle
     * to RX or TX. Costs under a millisecond and keeps us on frequency. */
    {CC1101_MCSM0, 0x18},
    {CC1101_FOCCFG, 0x16},

    /* Automatic gain control, tuned for OOK per DN022. In OOK the receiver
     * decides "carrier or no carrier" by comparing against a running average,
     * and these set how fast that average moves and how big a jump counts. */
    {CC1101_AGCCTRL2, 0x07},
    {CC1101_AGCCTRL1, 0x00},
    {CC1101_AGCCTRL0, 0x91},

    {CC1101_FREND1, 0xB6},
    /* 0x11 = for OOK use PATABLE[0] for "off" and PATABLE[1] for "on". */
    {CC1101_FREND0, 0x11},

    {CC1101_FSCAL3, 0xE9},
    {CC1101_FSCAL2, 0x2A},
    {CC1101_FSCAL1, 0x00},
    {CC1101_FSCAL0, 0x1F},
    {CC1101_TEST2, 0x81},
    {CC1101_TEST1, 0x35},
    {CC1101_TEST0, 0x09},
};

#define OOK_ASYNC_CONFIG_LEN (sizeof ook_async_config / sizeof ook_async_config[0])

static bool load_config(void)
{
    for (size_t i = 0; i < OOK_ASYNC_CONFIG_LEN; i++) {
        cc1101_write_reg(ook_async_config[i].addr, ook_async_config[i].value);
    }
    /* Read everything back. One wrong bit here is the classic symptom of a
     * loose jumper wire, and it is far easier to catch now than to debug as
     * "the radio sort of works". */
    for (size_t i = 0; i < OOK_ASYNC_CONFIG_LEN; i++) {
        if (cc1101_read_reg(ook_async_config[i].addr) != ook_async_config[i].value) {
            return false;
        }
    }
    return true;
}

/* Manual power-on reset sequence, datasheet section 19.1.2. */
static void reset_chip(void)
{
    gpio_put(PIN_RADIO_CSN, 0);
    sleep_us(10);
    gpio_put(PIN_RADIO_CSN, 1);
    sleep_us(50); /* datasheet: hold CSn high at least 40 us */

    uint8_t strobe = CC1101_SRES;
    select_chip();
    spi_write_blocking(RADIO_SPI, &strobe, 1);
    wait_miso_low(); /* MISO goes low again when the reset has finished */
    deselect_chip();
}

bool cc1101_init(void)
{
    /* The CC1101 uses SPI mode 0 (clock idles low, data sampled on the rising
     * edge), most significant bit first: exactly the SDK's default. */
    spi_init(RADIO_SPI, RADIO_SPI_HZ);
    gpio_set_function(PIN_RADIO_MISO, GPIO_FUNC_SPI);
    gpio_set_function(PIN_RADIO_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_RADIO_MOSI, GPIO_FUNC_SPI);
    /* With no module plugged in, MISO floats. The pull-up makes it read a
     * steady 1, so "nothing connected" reliably shows up as VERSION = 0xFF. */
    gpio_pull_up(PIN_RADIO_MISO);

    gpio_init(PIN_RADIO_CSN);
    gpio_put(PIN_RADIO_CSN, 1);
    gpio_set_dir(PIN_RADIO_CSN, GPIO_OUT);

    reset_chip();

    chip_version = cc1101_read_status(CC1101_VERSION);
    if (chip_version == 0x00 || chip_version == 0xFF) {
        return false; /* all zeros or all ones: nothing is answering */
    }
    return load_config();
}

uint8_t cc1101_version(void)
{
    return chip_version;
}

/* ---- Radio control -------------------------------------------------------- */

static bool wait_for_state(uint8_t wanted)
{
    /* Idle -> RX/TX includes a synthesizer calibration of about 0.8 ms. */
    absolute_time_t deadline = make_timeout_time_ms(20);
    do {
        uint8_t state = cc1101_read_status(CC1101_MARCSTATE) & CC1101_MARCSTATE_MASK;
        if (state == wanted) {
            return true;
        }
    } while (!time_reached(deadline));
    return false;
}

bool cc1101_idle(void)
{
    cc1101_strobe(CC1101_SIDLE);
    return wait_for_state(CC1101_MARCSTATE_IDLE);
}

bool cc1101_set_frequency(uint32_t freq_hz)
{
    if (!cc1101_freq_supported(freq_hz)) {
        return false;
    }
    cc1101_idle(); /* frequency registers may only change while idle */

    uint32_t word = cc1101_freq_to_word(freq_hz);
    cc1101_write_reg(CC1101_FREQ2, (uint8_t)(word >> 16));
    cc1101_write_reg(CC1101_FREQ1, (uint8_t)(word >> 8));
    cc1101_write_reg(CC1101_FREQ0, (uint8_t)word);

    /* The synthesizer has two oscillators and the 315 MHz band sits near
     * where they hand over, so there the chip must work out which one to use
     * during calibration (bit 1). The other bands skip that step. */
    cc1101_write_reg(CC1101_TEST0, freq_hz < 360000000u ? 0x0B : 0x09);

    /* Output power: entry 0 is used while GDO0 is low (0x00 = amplifier off),
     * entry 1 while it is high. */
    const uint8_t pa_table[2] = {0x00, cc1101_pa_code_0dbm(freq_hz)};
    cc1101_write_burst(CC1101_PATABLE, pa_table, sizeof pa_table);
    return true;
}

bool cc1101_start_rx(void)
{
    cc1101_idle();
    cc1101_strobe(CC1101_SRX);
    return wait_for_state(CC1101_MARCSTATE_RX);
}

bool cc1101_start_tx(void)
{
    cc1101_idle();
    cc1101_strobe(CC1101_STX);
    return wait_for_state(CC1101_MARCSTATE_TX);
}

int cc1101_read_rssi_dbm(void)
{
    return cc1101_rssi_to_dbm(cc1101_read_status(CC1101_RSSI));
}

void cc1101_set_rx_bandwidth(uint32_t hz)
{
    /* MDMCFG4 holds two things: the filter (top nibble) and the data-rate
     * exponent (bottom nibble). Read-modify-write so only the filter changes. */
    uint8_t mdmcfg4 = cc1101_read_reg(CC1101_MDMCFG4);
    mdmcfg4 = (uint8_t)((mdmcfg4 & 0x0Fu) | cc1101_chanbw_bits(hz));
    cc1101_idle(); /* like the frequency, only change it while idle */
    cc1101_write_reg(CC1101_MDMCFG4, mdmcfg4);
}

int cc1101_measure_rssi_dbm(uint32_t freq_hz, uint32_t settle_us, unsigned reads)
{
    if (!cc1101_set_frequency(freq_hz) || !cc1101_start_rx()) {
        return CC1101_RSSI_INVALID;
    }
    /* Entering RX starts the gain control at full gain; the reading is only
     * trustworthy once it has backed off to suit whatever is on the air. */
    sleep_us(settle_us);

    /*
     * The strongest of several readings, because a remote's carrier is only
     * on about half the time: one reading can land in a gap. Each reading is
     * itself the weaker of two back-to-back reads, the same guard against a
     * corrupt SPI read that app.c uses (CC1101 errata: a register the radio
     * is updating can read back wrong).
     */
    int strongest = CC1101_RSSI_INVALID;
    for (unsigned i = 0; i < reads; i++) {
        int first = cc1101_read_rssi_dbm();
        int second = cc1101_read_rssi_dbm();
        int reading = first < second ? first : second;
        if (reading > strongest) {
            strongest = reading;
        }
    }
    return strongest;
}
