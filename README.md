# DieselHeaterRemote

Remote control with feedback for a diesel heater from Jula.

> **Warning: this is a hobby project that controls something that burns diesel. Use it at your own risk.**
>
> - **It is hardly tested.** It has started and stopped one real heater once, and the limits that decide what the heater is doing come from a few runs at one power level.
> - **Danger to life:** exhaust contains carbon monoxide. It must be led outside, and there must be a carbon monoxide alarm where people are. Never start the heater in a garage or another enclosed space.
> - **Fire:** nothing flammable may be near the heater or its exhaust.
> - **Do not leave the heater unattended.** The heater's manual forbids it. Only start it when you are nearby and know that it is safe.
> - **Never cut the heater's 12 V** while it runs or cools down.
>
> Read [Safety](#safety) before you build or start anything. The project has no connection to Jula or the heater's manufacturer.

<img src="docs/remote.jpg" alt="The remote without its box: an ESP32-C3, display, three buttons, radio and battery. The display shows Starting" width="420">

The remote before it gets a box, while it starts the real heater.

**Status:** the original remote's signal has been recorded and decoded. The remote's display, buttons and CC1101 work on an ESP32-C3, with a simulated heater. The heater reacts to all four buttons sent from the ESP32-C3, and has been started that way. The logging program has been started on an ESP32-C3. The two-way link works between two boards, and the remote and the heater unit have their real programs. A start and a stop of the real heater have been logged. The heater unit follows the state correctly, and the heater has been started and stopped with our own remote. The data line has not been tried yet.

## Build your own

The [wiring diagram](docs/wiring.pdf) is four A4 pages in black and white: the heater unit, its 12 V side, the remote, and a list to tick off.

**Will it fit your heater?** It has only been tried with a Jula 034003 (TSD-Y2). Similar heaters can have another remote. This project needs one with a fixed code of 33 bits at 433.92 MHz and the timing in [the original remote's signal](#the-original-remotes-signal), and the same button for start and stop. You need an RTL-SDR to find out. If your remote is different, the program must be changed.

1. **Get the parts** in [Parts](#parts). You also need a multimeter, a soldering iron and a Linux computer with [PlatformIO](https://platformio.org), `rtl_433` and Python with NumPy.
2. **Test the program** on the computer: `pio test -e native`. Try the menus with `make -C sim run`.
3. **Record your own remote,** away from the heater and one button at a time, as described in [the original remote's signal](#the-original-remotes-signal). Then show the codes:

   ```sh
   python3 tools/frames.py --codes private/recordings/onoff/*.cu8
   ```

   The code that appears in most frames is the button's. Record it at least twice: if it differs, the remote has a rolling code and this method does not work.
4. **Fill in the codes and the key.** Git ignores both files. Never share them.

   ```sh
   cp include/heater_codes.example.hpp include/heater_codes.hpp
   cp include/link_key.example.hpp include/link_key.hpp
   ```

   Each file explains what to fill in. Use the same key for both units.
5. **Build the remote** from page 3 and upload `demo`. It has a pretend heater and transmits nothing.
6. **Build the heater unit** from page 1. Set the DC/DC converter to 5.0 V before it is connected. Upload `sensortest` and check each sensor: warm the thermocouple and measure a known current through the shunt, see [Testing the sensors](#testing-the-sensors).
7. **Check your transmission** with `radiotest` and the RTL-SDR, away from the heater. Then try `fieldtest` on site, starting with M.
8. **Try both units together** at the table with `heater` and `remote`, with the heater without power or out of range. Only cut its power when it is off and has cooled down.
9. **Mount the heater unit** from page 2, with the heater off, cooled down and without 12 V.
10. **Log some normal starts and stops** with the original remote, and leave our remote off. Compare them with [the logged run](#a-logged-run) and set `Limits` in `lib/unit/unit.hpp` from your own log.
11. **Make the first start with your own remote** on site, with the original remote at hand.

The rules for radio transmitters differ between countries. Check which frequencies, power and transmission times are allowed where you live. The units use at most +10 dBm on 433.92 and 434.40 MHz.

## The heater

Jula article number 034003, model TSD-Y2, 12 V and 4 kW. From the [manual](https://assets.cdn.jula.com/v2/313559?lastmodified=20260508080730), dated 2026-05-08:

- **The panel's screen** turns off after 5 minutes without a button press, both in standby and in operation. Any button wakes it.
- **Start** takes about 2 minutes to full operation in one place and 3-5 minutes in another. **Stop** takes about 3 minutes, or 3-5. The panel shows `CLER`. Do not cut the power before it has finished.
- **M on the original remote** switches between temperature and speed, and UP and DOWN adjust them.
- **It can stop and start by itself.** At 5 °C above the set temperature it runs for another 15 minutes and stops. At 5 °C below, it starts again. The panel also has a timer.
- **Supply:** 12 V, at least 15 A. The battery must not be charged while the heater runs.
- **Supervision:** the manual says that the heater must not be left without supervision when it operates. Remote start goes against that if nobody is there.

| Code | Meaning |
| --- | --- |
| E-01 / E-02 | Voltage below 10 V / above 17 V |
| E-03 | Glow plug: F1 short circuit, F2 open circuit |
| E-04 | Fuel pump: F1 short circuit, F2 open circuit |
| E-05 | Casing above 260 °C |
| E-06 | Fan: F1 short circuit, F2 open circuit, F3 no speed signal |
| E-07, E-08 | Communication between the panel and the controller. For E-08 the manual's remedy is instead about air or wax in the fuel line |
| E-09 | Casing temperature sensor: F1 short circuit, F2 open circuit |
| E-10 | Two failed ignitions in a row |
| E-11 | Ambient temperature sensor |
| E-12 | Controller above 100 °C |
| E-13 | Air inlet too hot |

## Goals

- Start and stop the heater from a distance.
- See what the heater is actually doing: state, temperatures, current, voltage and, if possible, error codes.
- Be told if a start fails.

## Design

Two units that talk to each other on 433 MHz:

- **The heater unit** sits by the heater. It listens to the data line and measures what the heater is doing, sends that to the remote, and starts and stops the heater by imitating the original remote.
- **The remote** shows the status on an OLED display and sends commands.

### Status

**Main source:** the data line between the heater and its panel. The heater unit only listens and does not transmit on it (see [the alternative](#alternative-transmitting-on-the-data-line)). It hopefully carries the heater's own state and error codes. The protocol has not been investigated yet.

**Check and fallback:** current and exhaust temperature. They are used if the data line cannot be decoded or stops responding. If the sources disagree, the state counts as unknown.

| Sign | Likely state |
| --- | --- |
| High current | The glow plug is on, start attempt |
| Exhaust temperature rises | The heater has ignited |
| No rise within a few minutes | Failed start |
| Exhaust temperature falls, fan running | Cooling |
| Low current, cold exhaust pipe | Off |

The thresholds will be set by logging a few real starts and stops.

### Start and stop

```
Remote  --own radio link-->  Heater unit  --imitated original remote-->  Heater
Remote  <--status----------  Heater unit  <--data line and sensors-----  Heater
```

1. The remote sends start or stop to the heater unit.
2. The heater unit checks the heater's state, so that it does not send start to a heater that is already running.
3. It reconfigures its CC1101 and transmits the same signal as the original remote.
4. It returns to its own link and watches the current and exhaust temperature to see whether the heater reacted.
5. The remote shows the result.

- The same CC1101 is used for both jobs, but only for one at a time.
- The original remote and the heater's panel work as usual. The state is therefore always based on the data line and the measurements, not on the last command sent.
- The method requires that the original remote's code is not a rolling code. If it is, another solution is needed.

The original remote has **the same button for start and stop**. The heater unit must therefore know the heater's state before it transmits:

| State | On start | On stop |
| --- | --- | --- |
| Off | Transmit | Do nothing |
| Starting or running | Do nothing | Transmit |
| Cooling | Wait until it is off | Do nothing |
| Unknown, for example after a sensor error | Do not transmit, show an error | Do not transmit, show an error |

ON/OFF only wakes the screen on the heater's panel if it is off. If it is already on, the same press starts or stops the heater, and the screen stays on for 5 minutes. The heater unit therefore does this:

1. Send M once. It wakes the screen but neither starts nor stops the heater.
2. Wait two seconds and check that the command still fits the heater's state.
3. Send ON/OFF once.
4. Check that the heater reacts. Otherwise show an error.

Then it does not matter whether the screen was on or off. If M is lost, ON/OFF at most wakes the screen or does what was intended.

After transmitting, the heater unit waits for the data line or the measurements to show a reaction. It does not transmit again until the state is certain. How long that takes will be determined from the logs.

The original remote's code and recordings of it must not be added to the project, because they can be used to start the heater.

### Alternative: transmitting on the data line

Start and stop could perhaps be sent on the data line instead of imitating the original remote. That will be decided once the data line has been logged and decoded.

Advantages: similar heaters often have separate commands for start and stop, so the shared button, the screen being awake and rolling codes do not matter. It may also be possible to set power or temperature.

| Method | For | Against |
| --- | --- | --- |
| Transmit in the gaps between the panel's messages | Simple wiring, panel stays | The panel can send conflicting commands |
| Sit between the panel and the heater and change only start and stop | No collisions, panel stays | If the unit breaks, the panel loses contact |
| Replace the panel | Full control | The unit is responsible for everything, including safe shutdown |

Requirements before anything is transmitted on the data line:

- The whole message is decoded, not just start and stop. On similar heaters it also contains limits for the fuel pump, fan and glow plug, and wrong values can cause too much fuel or overheating.
- The checksum is known and correct for every logged message.
- Transmissions do not collide with the panel.
- The wiring suits the data line's voltage and does not disturb the line when the ESP32 restarts or has no power.

Otherwise the imitated original remote is used.

## Parts

| Part | Heater unit | Remote | Comment |
| --- | --- | --- | --- |
| ESP32-C3 SuperMini | 1 | 1 | |
| CC1101 433 MHz with antenna | 1 | 1 | 3.3 V only |
| MAX6675 | 1 | | Exhaust temperature, 0 to 1024 °C |
| Type K thermocouple, insulated tip | 1 | | Often sold with the MAX6675 |
| DS18B20 | 1 | | Room or outlet air |
| INA226 | 1 | | Current and voltage |
| FL-2C shunt, 50 A | 1 | | Check that it is marked 75 mV |
| DC/DC converter | 1 | | 12 V to 5 V. Input for at least 20 V, preferably 30 V |
| Fuse with holder, at most 1 A | 4 | | One for the electronics' supply, close to the battery, and one each for IN+, IN- and VBS, close to the shunt |
| Switch | 1 | 1 | In the wire to the 5V pin |
| OLED SSD1306 0.96" | | 1 | |
| 12x12 push button | | 3 | |
| 18650 with holder and charging module | | 1 | The module must have battery protection (OUT+ and OUT-) |

### Resistors

An assortment box of metal film resistors, 1/4 W and 1%, covers everything.

| Value | Heater unit | Remote | Used for |
| --- | --- | --- | --- |
| 4.7 kΩ | 1 | | DS18B20, between data and 3.3 V |
| 47 kΩ | 1 | | Data line, in series to GPIO 20 |
| 82 kΩ | 1 | | Data line, from GPIO 20 to ground |
| 100 kΩ | | 2 | Voltage divider for battery measurement. The two should be about equal |

The data line values apply if the signal is 5 V. Measure first:

| Measured voltage | Wiring |
| --- | --- |
| 3.3 V | 10 kΩ in series, no resistor to ground |
| 5 V | 47 kΩ in series and 82 kΩ to ground, or 56 kΩ and 100 kΩ |
| 12 V | Do not connect. Another solution is needed, because the battery voltage varies |

### Good to have

- Breadboard and jumper wires
- Ceramic capacitors, 100 nF
- Heat shrink tubing

## Suggested pinout

The [wiring diagram](docs/wiring.pdf) shows the same thing for printing. The pins have been tried on real hardware, except the heater unit's data line. Compare with the markings on the board.

| GPIO | Heater unit | Remote |
| --- | --- | --- |
| 0 | I2C SDA (INA226) | Up button |
| 1 | I2C SCL (INA226) | OK button, can wake from deep sleep |
| 3 | MAX6675 CS | Battery voltage through a voltage divider |
| 4 | SPI SCK (CC1101 and MAX6675) | SPI SCK (CC1101) |
| 5 | SPI MISO (CC1101 and MAX6675) | SPI MISO (CC1101) |
| 6 | SPI MOSI (CC1101) | SPI MOSI (CC1101) |
| 7 | CC1101 CSN | CC1101 CSN |
| 9 | | Down button, same as the BOOT button |
| 10 | CC1101 GDO0 | CC1101 GDO0 |
| 20 | Data line, receive only, through a voltage divider | I2C SDA (OLED) |
| 21 | DS18B20 data | I2C SCL (OLED) |

- GPIO 2, 8 and 9 affect booting. Do not hold Down while the remote starts.
- The ESP32-C3 outputs text on GPIO 21 at boot. For that reason, do not connect the data line there.
- The buttons go between GPIO and ground, with the internal pull-up.
- All modules are powered from 3.3 V, so that the signals do not exceed what the ESP32 can take.

### CC1101 module

The module used is marked E07-M1101D and its pins are only numbered:

| Pin | Function | GPIO |
| --- | --- | --- |
| 1 | GND | |
| 2 | VCC, 3.3 V | |
| 3 | GDO0 | 10 |
| 4 | CSN | 7 |
| 5 | SCK | 4 |
| 6 | MOSI | 6 |
| 7 | MISO/GDO1 | 5 |
| 8 | GDO2, not connected | |

Other CC1101 modules can have a different order, also for GND and VCC. Check before connecting.

## Power supply and measurement

- Set the DC/DC converter to 5 V and measure it **before** connecting the ESP32 to the 5V pin. The one used is set to 5.0 V and 0.8 A. It held 5.0 V at 14.4 V in, and its parts were about 35 °C after 20 minutes with the ESP32 connected.
- If the shunt is 50 A / 75 mV, its resistance is 1.5 mΩ. The INA226 then measures in steps of about 1.7 mA.
- Remove the INA226 board's own shunt (often marked `R100`) when using the external one.
- The shunt goes in the heater's positive wire. Measure across the shunt's small screws. The thin wires are connected straight to the battery's positive, so each needs its own fuse.
- The shunt does not protect against overcurrent. Keep the heater's own fuse.
- Do not power the remote from USB and battery at the same time without having checked that it is safe. The same applies to USB and the DC/DC converter on the heater unit. Put a switch in the wire to the 5V pin.
- Charge the remote through the charging module's own port, never through the ESP32 while the switch is on. The remote can be on while it charges, but the switch should be off for a full charge. The battery level shows too high while charging.
- The DC/DC converter must join IN- and OUT- inside, because the heater unit gets its shared ground that way. Measure without power: close to 0 Ω.

## The original remote's signal

Measured with an RTL-SDR and decoded with `rtl_433` and `tools/frames.py`:

| Property | Value |
| --- | --- |
| Frequency and modulation | 433.92 MHz, OOK |
| Coding | Pulse width, 33 bits per frame |
| 1 and 0 | Short pulse about 256 µs, long pulse about 747 µs |
| Bit period | About 1000 µs |
| Gap between frames | About 7186 µs, about 39.4 ms from start to start |
| Buttons | ON/OFF, M, UP and DOWN, each with its own code |

The code is **fixed** in all recordings, not rolling: ON/OFF and M have the same code on different occasions, and no complete frame deviates for any of the buttons. A short press gives 3-4 frames, a longer one gives more. The last frame may be cut off.

The codes exist only in `include/heater_codes.hpp` and the recordings in `private/`. Git ignores both, and they must not be shared. In a new copy of the project, copy `include/heater_codes.example.hpp` to `include/heater_codes.hpp` and fill in the codes.

To record more presses, away from the heater:

```sh
mkdir -p private/recordings/onoff && cd private/recordings/onoff
rtl_433 -f 433.92M -s 1000k -S all      # stop with Ctrl+C
cd ../../..
python3 tools/frames.py private/recordings/onoff/*.cu8    # --codes also shows unknown codes
```

## Trying the radio transmitter

The program in `src/radiotest` imitates the original remote with a CC1101. Transmission is off at startup, is turned on with `t` and turns off again after a minute. The power is low, -10 dBm.

**Result:** M was sent once and recorded with an RTL-SDR on 433.92 MHz. All 7 frames were decoded as M by `tools/frames.py`, and the largest timing error was 6 µs. The heater's reaction was tried with the program below. The range has not been measured.

```sh
pio run -e radiotest -t upload
pio device monitor -e radiotest
```

1. Connect the CC1101 according to the pin table, with 3.3 V, and screw on the antenna.
2. Check that the program finds the CC1101.
3. Record your own transmission with the RTL-SDR, away from the heater, and compare it with the original using `tools/frames.py`.
4. Then try it on site by the heater, with the program below.

### By the heater, without a computer

The program in `src/fieldtest` uses the remote's display and buttons and can run from a power bank. Up and Down choose between M, UP, DOWN, ON/OFF and the power.

```sh
pio run -e fieldtest -t upload
```

- Nothing is transmitted until OK is held for one second, or two for ON/OFF. Each hold sends 4 frames once, as a short press on the original remote.
- The power is -10 dBm at startup. OK on *Power* switches between -10, 0 and +10 dBm.
- Stay by the heater with the original remote at hand, and start with a button other than ON/OFF. See also [Safety](#safety).

**Result:** three presses of M were recorded with an RTL-SDR and all 12 frames were decoded correctly. At the heater, all four buttons worked from about 1.5 m. With the panel dark, one ON/OFF press only woke the screen. The heater was also started from the ESP32-C3.

## The remote's menus

![Screens on the remote](docs/screens.png)

- **Up/Down** switches between status and readings, and between Yes and No in questions.
- **OK** asks whether to start or turn off the heater. Only what fits the heater's state can be chosen. No is preselected for start and Yes for stop.
- The display turns off after 30 seconds. The first press only turns it on. A new fault also turns it on.
- Reports older than 15 seconds do not count. The display then shows *Unknown* and nothing can be sent.
- If the heater does not react within 45 seconds, *No reaction* is shown. The command is never repeated automatically. The time is preliminary.

Try it in the terminal, with a simulated heater:

```sh
make -C sim run
```

The arrow keys and Enter are the buttons. The simulator uses the real link with a pretend radio, and `k` adds interference. The keys for disturbing the heater are shown in the simulator. The window should be at least 128 characters wide, otherwise the display is drawn smaller.

The same menus on an ESP32-C3, also with a simulated heater. The display is also drawn in the serial monitor, so no OLED or buttons are needed. Nothing is transmitted:

```sh
pio run -e demo -t upload
pio device monitor -e remote
```

The real program looks the same but asks the heater unit over the radio every two seconds, or once a minute while the display is off. While the display is off, the ESP32 is in light sleep between the questions and the radio is powered down. Any button wakes it. It does not sleep while a computer is connected by USB. The remote has been tried on its 18650 battery and works. With its display off, the heater unit heard it once a minute, and every two seconds after it was woken. **Not measured yet:** the current in sleep and the battery life. A power bank can turn itself off because the current is so low. It needs `include/link_key.hpp`. Without the sensors it can be tried against `linktest_heater` on the other board:

```sh
pio run -e remote -t upload
```

The arrow keys and Enter (or `u`, `n` and `o`) are the buttons. `v` switches between a small image and a large one that needs a window at least 128 characters wide. Ctrl+C quits.

## The link between the units

The messages are in `lib/link` and the radio in `src/radio`. They work together between two boards. The real programs for the remote and the heater unit use them.

The remote asks every two seconds and the heater unit answers with its status. Commands are sent the same way, and the answer tells whether they were accepted.

- **Signed:** every message has a signature (SipHash-2-4) made with a key that only the two units have. Other transmitters cannot give commands. The content is signed but not secret.
- **Cannot be replayed:** a command must contain a one-time token from the heater unit's latest answer. It changes after every command that is run and is valid for at most 20 seconds.
- **Run at most once:** if the answer is lost, the same command is sent again, up to five times, but the heater unit runs it only once.
- **Right state:** the heater unit checks for itself that start or stop fits the heater's state.

The protection only covers our own link. The original remote's fixed code can still be recorded and used by others, just as before, also when the heater unit transmits it.

The key belongs in `include/link_key.hpp`, which Git ignores. In a new copy of the project, copy `include/link_key.example.hpp` and fill in a random key, the same for both units.

| Property | Value |
| --- | --- |
| Frequency | 434.40 MHz, away from the original remote's 433.92 |
| Modulation | GFSK, 4.8 kBaud, 25 kHz deviation, 102 kHz bandwidth |
| Question and answer | About 0.12 s together |

### Trying the link

Two boards with a CC1101 each. The heater is a pretend one, and the original remote's codes are not included. **Both programs transmit by themselves**, at +10 dBm: the remote asks every two seconds and the heater unit answers.

```sh
pio run -e linktest_remote -t upload    # with display and OK button
pio run -e linktest_heater -t upload    # the other board
```

The display shows the number of answers, the signal strength and how long ago the last answer came. OK starts and stops the pretend heater. Both boards have the same USB ID, so connect one at a time when uploading.

**Result:** at the first test the heater unit answered every question, and a start command got through. The power was -10 dBm then, and the signal was usually about -36 dBm. With the remote's real program and +10 dBm, all 12 questions were answered, and the remote still had contact at about 50 m with the heater unit's board indoors. With the heater unit in the car, powered by the DC/DC converter, the remote has contact from indoors about 50 m away. The limit has not been reached. Both boards transmit roughly 30 kHz too low according to the RTL-SDR, which does not matter to the link since they are off by about the same amount.

## The heater unit's logic

The logic is in `lib/unit` and has been tested against a pretend heater on a computer. The program in `src/heater` connects it to the sensors and the radio. It does not read the data line. It has been tried together with the remote at the table. Without the sensors the remote shows *Unknown state* and cannot start anything. With them it shows *Off* and the readings. It has followed a real start and stop correctly, made with the original remote, see [the logged runs](#a-logged-run). It has also started and stopped the heater on command from the remote. The state is also *Off* when the heater has no power, because no current flows then.

```sh
pio run -e heater -t upload
pio device monitor -e heater    # a log once a second as CSV
```

**This program can start the heater.** It sends M and ON/OFF at 0 dBm, but only after a command from the remote. Without the current sensor the state is unknown, and all commands are refused.

- **State:** calculated from the current. The glow plug runs both at start and at stop, so what happened before decides what it means. If the reading is missing for five seconds, the state becomes unknown. A clearly negative current counts as missing, because the shunt's sense wires are then swapped.
- **After a restart** the unit does not know whether a glow plug that is on means start or stop. The state is then unknown until the heater is clearly running (about 30 seconds, or two minutes at low power) or off.
- **The exhaust temperature** is only an extra check. If it rises for 30 seconds while the heater seems to be off, the state is a fault, because the current sensor has probably come loose.
- **A failed start** is shown as a fault. The heater must then be started on site before remote start works again. This also applies if someone cancels a start from the panel.
- **Presses:** M wakes the panel's screen, and two seconds later ON/OFF is sent. Always exactly one ON/OFF per command, even if the heater does not react.
- **After a command** the unit is busy for 20 seconds, so that the state is certain before the next one.
- **Lost contact:** the heater keeps running until someone turns it off, with the remote, the original remote or the panel. **There is no automatic stop.** If the remote is out of range or its battery is empty, use the original remote or the panel.
- **If the program hangs,** the unit restarts after ten seconds. The state is then unknown until it is certain again.
- **A sleeping remote** still wakes and contacts the heater unit once a minute, so a new fault turns on its display.

### A logged run

Start and stop with the original remote, at one power level. The same run is used as a test, in `test/test_unit/real_run.hpp`.

| Time from start | Current | What happens |
| --- | --- | --- |
| Before | 0.11 A | Off |
| 0 s | 3 A, rising to 7.5-8.7 A | Start. The glow plug is on for about 208 seconds |
| 208 s | 1.4 A, rising to 2.8 A | The glow plug turns off, and the heater runs |
| 605 s | 5.5-8.9 A | Stop. It reacts within 1-2 seconds, and the glow plug is on again for about 95 seconds |
| 701 s | 1.45 A, falling to 0.3 A | The fan cools the heater |
| 862 s | 0.10 A | Off |

The whole run used about 1 Ah.

**The exhaust temperature was wrong in the first run.** It jumped with the current, about 156 °C per ampere, and showed 1024 °C or nothing while the glow plug was on. The likely cause is that the thermocouple's tip has electrical contact with the exhaust pipe, so that the voltage drop in the ground wire is added to its signal. Insulate the tip with something that can take the heat, or use an ungrounded thermocouple.

**The second run** was made with this logic in the heater unit and the thermocouple fixed. The currents and times were almost the same. The state was *Starting* 4 seconds after the start, *Running* 20 seconds after the glow plug went off, *Cooling* 7 seconds after the stop and *Off* about 5 seconds after the heater went quiet. The exhaust temperature rose smoothly from 8 to 160 °C, without jumps.

**The third run** was started and stopped with our own remote, with the heater unit in the car. Both commands got through with one M and one ON/OFF each. The current rose 2 seconds after ON/OFF at the start, and changed after 4 seconds at the stop. The signal from the remote was about -28 dBm, and every state was right.

All limits are in `Limits` in `lib/unit/unit.hpp`. They fit all three runs, but are **preliminary**. Not seen yet:

- Other power levels. At low power the heater could draw as little as its fan does when it stops.
- A failed ignition, and whether the heater then tries again by itself.
- What ON/OFF does while the heater is cooling down. The unit never sends it then, but its picture of the state can be wrong.
- The heater stopping and starting by itself. It should look like any other stop and start.

## Testing the sensors

The program in `src/sensortest` reads all sensors once a second and prints CSV. It controls nothing.

```sh
pio test -e native            # runs all tests on the computer
pio run -t upload             # builds and uploads to the ESP32-C3
pio device monitor            # shows the values
```

Save a log:

```sh
mkdir -p logs
pio device monitor --quiet | tee logs/start-1.csv
```

- The thermocouple's tip must not have electrical contact with the exhaust pipe, see [the logged run](#a-logged-run).
- Start with only USB and the sensors, without the heater. An empty field means the sensor does not answer.
- Power the ESP32 from **either** USB or the DC/DC converter, not both.
- When the INA226 measures the heater, the ESP32 and the 12 V battery must share ground. Without it the current reads far too low, and the error grows with the voltage.
- **Tested at the table:** with a 47 Ω resistor the shunt and INA226 showed 0.252 A at 12 V and 0.123 A at 6 V, as expected. The thermocouple followed when it was warmed to 77 °C, and the DS18B20 showed room temperature.
- If the current is negative, the shunt's sense wires are swapped.
- The MAX6675 shows 0 even when it is colder than 0 °C.
- If the serial port is not found when uploading: hold BOOT, press RESET and release BOOT.

## Measuring the data line

Done with an oscilloscope before anything is connected to the ESP32:

1. Find out which wire is negative, positive and data. Do not trust the colours.
2. Connect the probe's ground to negative and the probe tip to data.
3. Measure the highest voltage. It determines [the resistors](#resistors).
4. Measure the shortest pulse. 40 µs corresponds to 25,000 baud, which many similar heaters use.

Never connect the data line directly to the ESP32. The ESP32 and the heater must share ground.

## Connecting the data line

The ESP32 is connected in parallel to the data line and only listens. The panel stays connected as usual. The diagram applies when the signal is 5 V, see [the resistors](#resistors) for other voltages. Not tried on real hardware.

```
Heater ---- positive ---------------- Panel    (not connected to the ESP32)
Heater ---- negative --*------------- Panel
Heater ---- data ------|----*-------- Panel
                       |    |
                       |  [47 kΩ]
                       |    |
                       |    *-------- GPIO 20
                       |    |
                       |  [82 kΩ]
                       |    |
                       *----*-------- GND
```

`*` is a connection. The data wire does not connect to negative where they cross. Place the resistors close to the ESP32 and keep the wires short.

Power supply, never use both at the same time:

| When | Supply |
| --- | --- |
| Logging | USB from the computer, preferably a laptop on battery |
| Finished build | 12 V battery, fuse, DC/DC at 5 V, then the ESP32's 5V and GND |

Do not take power from the panel's cable.

First connection:

1. Make sure the heater is off and fully cooled down. Then disconnect its 12 V.
2. Connect negative first and then data through the resistors, but leave GPIO 20 for later. Check that nothing is shorted.
3. Turn on the heater's 12 V and measure at the point where GPIO 20 will go. It must be at most 3.3 V.
4. Disconnect the heater's 12 V again, connect GPIO 20 and plug in USB.
5. Turn on the heater's 12 V and start the log.

Disconnect the data wire if the panel behaves strangely.

## Logging the data line

The program in `src/datalog` prints every message on the data line with time, time since the last one, length and content. It never transmits on the line. Measure the line and connect the voltage divider first.

```sh
pio run -e datalog -t upload
mkdir -p logs
pio device monitor -e datalog --quiet | tee logs/data-1.csv
```

- The speed is 25,000 baud. Change `DATALOG_BAUD` in `platformio.ini` if the measurement shows something else.
- The signal should be high when idle. If it is low, set `DATALOG_INVERT` to 1.
- If receive errors are reported, the speed, polarity or wiring is wrong. This is normal when the voltage divider is connected but the data line is not.
- Note the time of each start and stop, and when the screen turns on and off, so that the log can be interpreted.

## Plan

1. Get each sensor working separately on the heater unit.
2. Measure the data line's voltage and speed with an oscilloscope.
3. Log the data line, current and temperatures during a few starts and stops with the heater's normal controls.
4. Decode the data line and compare it with the measurements. Then choose whether start and stop should use the data line or the radio.
5. Get the radio link working in both directions and show the status on the remote.
6. Record the original remote with an RTL-SDR and find its frequency, modulation and code.
7. Try start and stop with the chosen method, on site by the heater.
8. Connect start and stop to the remote and the status.

## To find out

- [x] The heater's model and article number
- [x] The heater has its own 433 MHz remote
- [x] The original remote's frequency, modulation and code
- [x] The code is fixed
- [x] The ON/OFF code is confirmed
- [x] A short press gives 3-4 frames
- [ ] Should start and stop use the data line or imitate the original remote?
- [x] The original remote has the same button for start and stop
- [x] A short press wakes the screen, another starts or stops
- [x] The screen is on the heater's panel
- [x] Is the same signal sent for both presses? The ESP32-C3 sends the same signal each time, and both wake and start work
- [x] How long does the screen stay awake after a press? 5 minutes according to the manual, not timed
- [x] How quickly do start and stop show in the current? Within 1-4 seconds
- [ ] Does the current show when the screen turns on?
- [x] What does the current look like at shutdown? The glow plug runs for about 95 seconds, and then the fan slows down
- [x] If contact with the remote is lost while the heater is running, it keeps running until someone turns it off
- [ ] Which wires go to the panel, and which one is data?
- [ ] The data line's voltage and speed
- [ ] Does the data line show the state, error codes and whether the screen is awake?
- [x] Is the shunt marked 75 mV? Yes, 50 A 75 mV.
- [x] The temperature board is a MAX6675
- [x] Desired range: about 50 m, from indoors to the car

## Safety

- Turn off with the heater's own stop command, never by cutting the power. It must be allowed to cool down.
- Leave the heater's own protections in place.
- Have a carbon monoxide alarm where people spend time, also in the car.
- Lead the exhaust outside, without leaks and away from doors, windows and air intakes.
- Remote start may only be used when nothing flammable is nearby. Never in a garage or another enclosed space.
- Do not leave the heater unattended. Its manual forbids it.
- Do not charge the battery while the heater runs, so do not run the engine either. This is also from the manual.
- Keep the remote away from children, and without power when it is not used. It can start the heater.
- The original remote's code is fixed. Anyone who records it can start the heater, with or without this project. Cut the 12 V, after cooling, when the heater is not going to be used for a long time.
- Work on the 12 V side only with the heater off, cooled down and the battery disconnected.

## References

- Afterburner by Ray Jones, an ESP32 project for similar heaters. Whether it suits this model has not been checked.

## Licence

Copyright (C) 2026 lemssmel

The project may be used, changed and distributed under the [GNU General Public License version 3](LICENSE) (GPL-3.0-only). It comes without any warranty.

The libraries fetched during the build have their own licences: OneWire (MIT-like), DallasTemperature (LGPL) and Arduino support for the ESP32 (LGPL-2.1-or-later).
