# Bring-up Checklist

Work through this top to bottom the first time firmware runs on a Fulgora board.
Open a USB serial terminal before plugging in (115200 is fine, it's USB CDC).

## 0. Before power

- [ ] J3 (OUT) pin 2 = SPI1_TX, pin 3 = SPI1_RX (fixed in the Nov 10 schematic — check the PCB matches)
- [ ] No shorts between 3V3/5V and GND

## 1. Flash and boot

- [ ] Build with `-DFULGORA_DEV_PICO=OFF`, hold BOOT, plug USB, drag `fulgora.uf2` on
- [ ] Serial shows the `=== Fulgora PCB ===` config block
- [ ] LEDs show `100` (device 4, GPIO expander)

If nothing shows up: check the 12 MHz crystal is running and `PICO_XOSC_STARTUP_DELAY_MULTIPLIER`
in `boards/fulgora.h`.

## 2. I2C scan

The boot scan prints OK/-- for each device:

| Device | Bus | Pins | Addr | Test point |
|---|---|---|---|---|
| IMU ICM-42605 | I2C0 | 16/17 | 0x68 | TP14/TP15 |
| Temp LM75ADP | I2C1 | 18/19 | 0x48 | TP16/TP17 |
| Hall TMAG5273A2 | I2C0 | 20/21 | 0x35 | TP19/TP18 |
| GPIO TCA9534 | I2C0 | 4/5 | 0x20 | TP13/TP12 |
| Color VEML3328 | I2C1 | 22/23 | 0x10 | TP20/TP21 |
| LED IS31FL3254 | I2C0 | 24/25 | 0x30 | TP22/TP23 |

For a `--`: check pull-ups on that pair, solder on the part, and the address strap.
The LED driver may show `--` until SDB (GPIO29) is high — select device 6 and check again.

## 3. UI

- [ ] BTN1 steps 4 → 5 → 6 → 1 …, BTN2 goes back; one step per press, no double steps
- [ ] Serial prints `[core1] acting as ... (ok)` for each device

## 4. Each device (select it, then check the status line says no "(no data)")

- [ ] GPIO: flip DIP switches, the packet byte changes (ON = 0)
- [ ] Temp: value ≈ room temperature × 256
- [ ] IMU: board flat → Z accel ≈ +2048 (1 g at ±16 g range)
- [ ] Hall: bring a magnet close, values move
- [ ] Color: cover the sensor → values drop
- [ ] LED: send a packet with LED bytes set (test source or debug board), LEDs light

## 5. SPI daisy chain

- [ ] Scope/logic analyzer on SPI0: CS low for the whole 56 bytes, mode 3 (SCK idles high)
- [ ] Status line `rx` counts up, `bad` stays at 0
- [ ] On SPI1 out: our Board ID bit is set and our section has data
- [ ] Two boards: OUT of one into IN of the next, the second sees the first's bit

No other board yet: build a Pico with `-DFULGORA_SPI_TEST_SOURCE=ON` and wire its SPI1
(GP12–15) to the board's SPI0 input, and the board's SPI1 back to the Pico's SPI0 to close the ring.
