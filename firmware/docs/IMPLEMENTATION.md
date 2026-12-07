# Fulgora Firmware — Implementation Notes

Firmware for the Fulgora board of the RoboCup PCB mini-projects (RP2040, Pico SDK, C++17).
The board sits in the SPI daisy chain, acts as one of the six I2C devices (picked with the
buttons), and adds that device's data to the 56-byte packet before passing it on.

Our assigned driver is the **TCA9534 GPIO expander** (`lib/tca9534`, see its README).
The other five devices use the other teams' drivers from the combined driver release.

## Layout

```
firmware/
├── CMakeLists.txt          build options: FULGORA_DEV_PICO, FULGORA_SPI_TEST_SOURCE
├── boards/fulgora.h        Pico SDK board definition for the PCB
├── src/
│   ├── main.cpp            core 0: SPI daisy chain loop
│   ├── core1.cpp/.hpp      core 1: UI + reading the selected device
│   ├── board_config.hpp    every pin and I2C address (checked at compile time)
│   ├── packet.hpp          56-byte packet layout, big-endian helpers
│   ├── daisy_chain.*       SPI0 slave RX (DMA + CS interrupt), SPI1 master TX
│   ├── i2c_bus.*           6 devices sharing 2 I2C controllers, one mutex each
│   ├── sensors.*           wake/sleep/read for the six devices
│   ├── shared_state.*      data shared between the cores, behind a mutex
│   └── ui.*                buttons (IRQ + debounce) and the 3 LEDs
├── lib/
│   ├── tca9534/            our assigned driver (full API + README)
│   ├── IMU/                gleba (updated release)
│   ├── TempSensor/         aquilo
│   ├── hall-effect-sensor/ nauvis
│   ├── color-sensor/       Topher's release
│   └── LEDController/      vulcanus
└── docs/                   this file + bring-up checklist
```

## Building

```
cmake -S . -B build -G Ninja                         # Raspberry Pi Pico (default)
cmake -S . -B build -G Ninja -DFULGORA_DEV_PICO=OFF  # Fulgora PCB
cmake -S . -B build -G Ninja -DFULGORA_SPI_TEST_SOURCE=ON   # generate test packets
ninja -C build                                       # -> build/fulgora.uf2
```

Debug output is USB serial only (GPIO0/1 are SPI0, so no UART).

## How it works

### Core split

| Core 0 (`main.cpp`) | Core 1 (`core1.cpp`) |
|---|---|
| SPI0 slave receive, SPI1 master send | all I2C traffic |
| fills the packet from the shared sample | reads the selected device on a timer |
| status printing | buttons + LEDs |

They share one mutex-protected struct (`shared_state`): the selected role, the latest
sample, and (LED role only) the colors requested by the incoming packet. The lock is only
held while copying, never during I2C or SPI. Both cores sleep with
`best_effort_wfe_or_timeout()`; the SPI chip-select IRQ, button IRQs and `__sev()` wake them.

### Packet flow (core 0)

1. DMA copies SPI0 bytes into a buffer while CS is low.
2. On the CS rising edge an interrupt checks exactly 56 bytes arrived (otherwise the frame is
   dropped, so a board that boots mid-frame re-syncs on the next one).
3. The main loop takes the packet, writes the selected device's section from the latest sample,
   ORs in that device's Board ID bit (device number, bit 0 = debug board), and sends it out
   SPI1 with a software-controlled CS held low for all 56 bytes.
4. If there's no valid sample yet the packet is forwarded unchanged, so one board can't break
   the chain.

SPI is mode 3 because the RP2040's PL022 in slave mode needs CS to toggle between bytes when
CPHA = 0; with CPHA = 1 CS can stay low for the whole packet.

### Device roles and data

| # | Role | Packet bytes | What we send | Read every |
|---|---|---|---|---|
| 1 | IMU (ICM-42605) | 0–11 | raw accel X/Y/Z, gyro X/Y/Z (±16 g: 2048 LSB/g, ±2000 dps: 16.4 LSB/dps) | 20 ms |
| 2 | Temperature (LM75) | 12–13 | raw register, = °C × 256 | 250 ms |
| 3 | Hall (TMAG5273A2) | 14–19 | raw X/Y/Z, ±32768 = ±133 mT | 20 ms |
| 4 | GPIO expander (TCA9534) | 20 | DIP switch inputs, raw (switch ON = 0) | 50 ms |
| 5 | Color (VEML3328) | 21–30 | raw R, G, B, C, IR | 100 ms |
| 6 | LED controller (IS31FL3254) | 31–54 | colors currently shown on the 8 RGB LEDs | on request |

Only the selected device is read. Switching roles puts the old one in its low-power mode where
its driver has one (hall sleep, color shutdown, LED driver reset + SDB low; the IMU and
TempSensor drivers have no sleep call) and wakes the new one. If a device doesn't answer,
core 1 retries once a second.

### Using the other teams' drivers

`src/sensors.cpp` is the only file that talks to them. A few things in the released drivers
would break on our board, so the adapter works around them without editing their code:

| Driver | Issue | What `sensors.cpp` does |
|---|---|---|
| LEDController | `AD_GND` = 0x60 is the 8-bit address; the SDK needs 7-bit 0x30 | passes 0x30 |
| LEDController | `write_led()` loops channels 0-23, but channels are 1-24 (every color off by one) | calls `setLFP(1..24)` itself |
| LEDController | `setFMS()` reads into an uninitialized pointer; `write_bytes()` drops the last data byte | never calls `setFMS()`; keeps default FMS, HFP = 255, color in LFP |
| hall-effect-sensor | `init_hall_effect()` calls `i2c_init(100 kHz)` and sets up its pins | called under the bus lock, then baud set back to 400 kHz |
| TempSensor | constructor calls `i2c_init(100 kHz)` | constructed lazily under the bus lock, then baud restored |

These were reported to the owning teams; drop the workarounds once fixed.

LED role: the board shows the LED bytes from the incoming packet on its 8 RGB LEDs and
reports the colors it is actually showing.

### UI

- BTN1 = next device, BTN2 = previous device (wraps around).
- The 3 LEDs show the device number (1–6) in binary, LED1 = bit 0. Default at boot is 4
  (GPIO expander, `100`).
- Buttons use edge interrupts; each edge restarts a 20 ms quiet timer and the level is only
  trusted once it has been stable that long (the board has no RC debounce).

### I2C bus sharing

i2c0 serves the TCA9534, IMU, Hall and LED driver; i2c1 the temperature and color sensors.
If one peripheral input is mapped to several GPIOs the RP2040 ORs them together, and an idle
I2C line is high, so a second attached pair would make SDA read 1 forever. `i2c_bus` therefore
keeps exactly one pair attached per controller, detaching the old pair (`GPIO_FUNC_NULL`)
before attaching the new one, under a per-controller mutex (`BusLock`).

## Testing

- Builds for the Pico, the PCB and test-source mode. `-Wall -Wextra` is clean for our code;
  the remaining warnings are in LEDController (including the `setFMS()` bug above).
- Host-side tests with mocked Pico SDK functions cover: packet layout, the TCA9534 driver
  against a simulated chip, I2C pin routing (never two pairs on one controller), the SPI frame
  check, the adapter running the other teams' real drivers against simulated chips (including
  the workarounds above), debounce, role stepping and packet filling for every role.
- Not yet run on hardware. See `BRINGUP.md`.

## Open questions

- Is one frame exactly one CS-low period of 56 bytes?
- What should go back on MISO to the previous board? (zeros for now)
- Should the DIP byte be raw (ON = 0) or inverted?
- What exactly should the LED-controller role do? (see above)
