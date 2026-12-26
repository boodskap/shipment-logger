# Shipment Logger

A small box that travels with your goods. It takes the temperature, feels every hard shock, and stores each reading with its age. Whenever a [home receiver](https://github.com/boodskap/lora-receiver) or a LoRaWAN gateway hears it, it sends what it has stored. You can print and build it yourself.

![The logger on the lid of a crate](docs/images/logger.png)

![Top and bottom of the circuit board](docs/images/pcb.png)

![The board with the radio boards on it](docs/images/pcb_assembled.png)

> [!IMPORTANT]
> **It is not cleared for air freight.** Its radio sends by itself whenever the battery is plugged in. Do not send it by air without the airline's written approval. [More about this](#air-freight)
>
> **It is not a certified recorder.** Do not use it as the only proof for medicine, vaccines or food, or for an insurance claim. Do not put it with explosive or flammable goods.

> [!NOTE]
> This is an open-source prototype, shared for you to build, learn from and improve. The programs are tested on a computer, and trying them on real boards is the next step. Please review the design for your own needs and use it at your own discretion. If you build one, we'd love to hear how it goes.

**For:** transport and logistics, manufacturing, electronics, glass and ceramics, furniture, art and exhibitions, spare parts, warehouses.

## What it does

- **Feels shocks from about 6 g to 200 g,** in every direction, all the time. A strong one is stored at once.
- **Takes the temperature every 5 minutes,** and stores a reading every half hour with the warmest and the coldest since the one before.
- **Forgets nothing on the way.** It has room for 65,000 readings, which is more than three years at the usual pace. They stay when the battery is empty.
- **Sends the oldest first,** so that the newest ends up on the screen. Each reading says how long ago it was measured.
- **Gives you everything as a table** over USB, for a spreadsheet, also when no receiver was ever in range.
- **Runs 4 to 6 months on a charge.** That is [worked out, not measured](#battery-life). It charges with any USB-C cable.
- **Screws or straps on.** 128 × 42 × 33 mm, about 110 g (worked out).
- **Home receiver or LoRaWAN.** Both can pass the readings on to [Boodskap](https://boodskap.io), an IoT platform.

```mermaid
flowchart LR
  A[Logger on a crate] -- stores on the way --> A
  A -- LoRa, on arrival --> R[Home receiver]
  A -- LoRaWAN, where there is a gateway --> G[Gateway and network server]
  R -- home Wi-Fi --> S[Boodskap]
  G --> S
```

It has no solar panel, because it travels in dark trucks and stores. It does not know where it is: it has no satellite receiver.

## Contents

[Parts and cost](#parts-and-cost) · [Printing](#printing) · [Wiring](#wiring) · [Circuit board](#circuit-board) · [Loading the firmware](#loading-the-firmware) · [Assembly](#assembly) · [Fitting it to the goods](#fitting-it-to-the-goods) · [Using it](#using-it) · [How it works](#how-it-works) · [Battery life](#battery-life) · [LoRaWAN](#using-a-lorawan-gateway) · [Air freight](#air-freight) · [Limits and cautions](#limits-and-cautions) · [Packaging](#packaging) · [To make this a product](#to-make-this-a-product)

## How it fits together

![Cutaway of the logger on a crate](docs/images/cutaway.png)

![Exploded view of the logger with every part named](docs/images/exploded.png)

The temperature sensor has its own vented end, behind a wall, so that the battery and the processor warm it less. The pictures are drawn from the 3D model. Small details on the bought boards are simplified, and the antenna, the foam and the wires are left out. They show the logger with its [circuit board](#circuit-board). It can also be [wired by hand](#wiring), in the same case.

## Parts and cost

One logger costs about **₹5,100** in parts when wired by hand, or about **₹3,500** plus the board with the [circuit board](#circuit-board), because the bare shock sensor chip is cheaper than a ready-made board with it. Add about ₹250 for the case and small things, and delivery. The [receiver](https://github.com/boodskap/lora-receiver#parts-and-cost) costs about ₹3,100 and serves many sensors. Prices were seen in December 2026, and those marked "est." are estimates. DigiKey may add tax at checkout.

| Part | About ₹ |
|---|---|
| Seeed XIAO nRF52840 with Wio-SX1262 radio and antenna, sold as a kit ([Robocraze](https://robocraze.com/products/seeed-studio-xiao-nrf52840-module-wio-sx1262-kit-for-meshtastic)) | 1,519 |
| Shock sensor ADXL375, **one** of these two: | |
| &nbsp;&nbsp;Adafruit 5374 board, for wiring by hand ([Thingbits](https://www.thingbits.in/)) | 2,890 |
| &nbsp;&nbsp;ADXL375BCCZ chip, for the circuit board ([DigiKey India](https://www.digikey.in/)) | 1,251 |
| Temperature sensor, GY-SHT31-D board ([Probots](https://probots.co.in/)) | 399 |
| LiPo battery 103040, 3.7 V 1200 mAh, with protection ([Probots](https://probots.co.in/3-7v-1200mah-lipo-battery-103040-open-ended.html)) | 269 |
| JST plug and socket with wires, 2-pin ([Probots](https://probots.co.in/jst-sm-2-pin-connector-pair-15cm-wire.html)) | 39 |
| PETG, about 74 g, and TPU, about 1 g | 90 (est.) |
| Four M2.5 × 8 mm and three M2 × 5 mm pan head screws, soft foam, silicone, tape | 160 (est.) |

- The receiver shows the logger as "Shipment". It needs the version from 26 December 2026 or later.
- Check that the battery has a protection board under its yellow tape, and room: 40 × 30 × 10 mm fits.
- Any SHT30, SHT31, SHT35, SHT40, SHT41 or SHT45 board up to 13 × 10 mm should do. The program finds out which kind it is.
- For the circuit board: the [parts list](hardware/pcb/fabrication/shipment_logger_parts_list.csv), a lead with a JST PH 2-pin plug for the battery, and one with a JST XH 4-pin plug for the temperature sensor.

You also need a soldering iron, a meter, a USB-C cable and a USB charger.

## Printing

The STL files in [`hardware/stl`](hardware/stl) are already turned the right way up, and none needs supports. The two 3MF files hold whole plates, one for each material. [The STEP file](hardware/shipment_logger.step) and [the parametric source](hardware/source) are there for changes.

| File | Material | Walls | Infill |
|---|---|---|---|
| `tub` | PETG | 6 | **100%** |
| `lid` | PETG | 6 | 50% |
| `usb_plug_TPU` | TPU | 4 | 100% |

Use a 0.4 mm nozzle, 0.2 mm layers and well dried filament. **Do not print the tub lighter:** it holds the battery in a fall. PLA is not suitable, because it goes soft in a hot truck.

## Wiring

This is the way to build it by hand. The [circuit board](#circuit-board) below replaces it. The diagram is also in [a PDF](docs/wiring_diagram.pdf) for printing.

![Wiring diagram with every part named](docs/images/wiring.png)

| XIAO | Shock sensor | Temperature sensor |
|---|---|---|
| 3V3 | VIN | VIN |
| GND | GND | GND |
| D6 | SCL | SCL |
| D7 | SDA | SDA |
| D0 | INT1 | |
| BAT+ and BAT− pads | | Battery + and −, through the plug |

**Cut pin D0 before you join the two boards.** The radio board ties D0 to 3V3 through 10 kΩ and has a button on it. That would hide the shock sensor's signal.

1. Find D0: the first pin on the left, with the XIAO's USB socket at the top.
2. Cut that pin flush with its black strip, so that it cannot enter the radio board.
3. Solder the battery's socket lead to the BAT pads under the XIAO, before the radio board covers them.
4. Plug the boards together. With no battery and no USB, a meter must not show about 10 kΩ between D0 and 3V3 on the XIAO.
5. Solder the wire from INT1 to the D0 pad on top of the XIAO.
6. On the back of the shock sensor board, cut the small bridge that feeds its light. The light would use more than everything else together.
7. Check with a meter that 3V3 and GND are not joined.

Solder everything before the battery goes into the case.

## Circuit board

The pictures of the board are [at the top of this page](#shipment-logger).

The board replaces the wiring above. The radio boards are the same bought ones, and the program does not change. The shock sensor chip sits on it between two screws. It also adds protection against a battery plugged in the wrong way round, pull-up resistors and capacitors.

> [!IMPORTANT]
> This board has been designed and checked on a computer only. Nobody has made or tested one. Have someone qualified review it before you order it.

**Try its shape on paper first.** Print the [paper template](hardware/pcb/fabrication/shipment_logger_paper_template.pdf) on A4 at 100 % ("Actual size"), check its rulers, stick it on card, cut it out and lay it in the printed case. It shows the outline, the screw holes and the height, not the circuit.

**Order it** with [`shipment_logger_gerbers.zip`](hardware/pcb/fabrication/shipment_logger_gerbers.zip): 2 layers, 1.6 mm thick, lead-free finish, 35.3 × 36.8 mm. **Let the maker fit the small parts:** the shock sensor has its contacts underneath and cannot be soldered with an iron. The [parts list](hardware/pcb/fabrication/shipment_logger_parts_list.csv) and the [placement file](hardware/pcb/fabrication/shipment_logger_placement.csv) are for that. Fill in the shop's part numbers yourself, because we have not checked any, and look at the maker's preview for each part's direction. The [schematic](hardware/pcb/fabrication/shipment_logger_schematic.pdf) shows the circuit, and the folder [`hardware/pcb`](hardware/pcb) opens in KiCad 9.

| Plug | For |
|---|---|
| BATTERY (JST PH, 2 pins) | The battery, + and − as marked |
| SENSOR (JST XH, 4 pins) | The temperature sensor: VIN, GND, SCL and SDA as marked |

1. Solder the two sockets.
2. Solder a short stiff wire to each BAT pad under the XIAO, pointing straight down. Put the XIAO on with these wires through the two inner holes, + to +. Check that they touch nothing else, solder the 14 pins and then the two wires, and cut them short. D0 needs no cut here, because the board does not lead it to the radio.
3. Solder two 1 × 7 pin rows for the radio board. Plug it on **face down, with its button at the end marked BUTTON**. The wrong way round puts the supply on the wrong pins. Fit the antenna.
4. Cut everything that sticks out below the board to 1.5 mm or less.
5. Check with a meter that BAT+ and GND, 3V3 and GND, and 5V and GND are not joined.
6. Power it from USB only at first, without the battery, and load the program. Then unplug USB, check the battery plug's + and − with a meter, and plug it in.

Measure your radio kit before you order. The height of the radio board's sockets (8.5 mm assumed), the thickness of both boards (1.2 mm) and the length of the pins are our estimates. In the 3D model the board fits the case with these sizes.

## Loading the firmware

The program loads from the Arduino IDE over USB-C. **Fit the antenna before you power the radio.**

1. In Preferences, add this board address: `https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json`
2. In Boards Manager, install **Seeed nRF52 Boards**. In Library Manager, install **RadioLib 8.0.0**.
3. Open `firmware/shipment_logger`, choose **Seeed XIAO nRF52840**, and upload. If the port does not appear, press the reset button twice quickly.

**Then give it the key of your home.** Until then it speaks with a key that is published in this repository, so anybody could pose as your sensor. On the receiver's page, open **Add a sensor** and press **Show the line**. With the sensor on USB, open the Serial Monitor, with line ending "New Line", send that line, and close the Serial Monitor again. You can do this now, before you close the case.

The green light blinks once when the radio works. Five red blinks mean that the radio was not found.

## Assembly

Test everything on the table first: load the program, see that the logger appears on the receiver's web page without "Sensor needs checking", and knock it on a book. Finish all soldering before the battery goes into the case.

1. **Temperature sensor.** Fix it to its small pillar in the vented end with double-sided tape, chip upwards. Lead its wires through the notch in the wall, and close the notch with silicone, so that no warm air comes through.
2. **Boards.** With the circuit board: lay it on its three posts, with the USB socket at the opening, and fix it with three **M2 × 5 mm** screws. Longer ones can come through the floor. By hand: screw the shock sensor board to the two posts it covers. The radio stack goes beside it at the USB opening, on thin double-sided tape. **The shock sensor must sit firmly.** On foam or tape it would feel something else than the case does.
3. Try a USB cable before you go on.
4. **Battery.** Lay it flat between its walls. Its wires go over the wall, and must not be pinched. Never press, bend or pierce it. Stick 2 to 3 mm of soft foam on top, where the two feet of the lid come down: they should touch the foam and hold the battery, without squeezing it.
5. **Antenna.** Stick it flat under the lid, between the two feet and away from the battery's wires.
6. Glue the rubber plug's peg into its small seat beside the USB opening.
7. Check the battery's + and − with a meter against the plug on the board. If they are swapped, change the plug one wire at a time, so that the two never touch.
8. Plug it in and close the lid with the four side screws. The lid must close without force.

## Fitting it to the goods

- **Screws:** one 4 mm wood screw in each ear, into the crate. Check first that it cannot reach the goods.
- **Straps:** up to 12 mm wide, through the two slots at each end and round the box.
- Fit it firmly to the thing whose shocks you want to know. On the outside of a box it feels the box, not the goods in their foam.
- **Metal stops the radio.** Inside a steel container it will store, and send when the doors are open.
- Keep it out of the sun, and leave the small slots at the vented end free.
- Label it, and tell the carrier. The label should say what it is, that it holds a lithium battery and a radio, and whom to call.

## Using it

1. Set up the [LoRa Receiver](https://github.com/boodskap/lora-receiver) where the goods leave or arrive, and open its web page. The logger has its own card there, where you can name it.
2. Charge the logger and set the limits on that page **while it is in range**. They reach the logger with its next reading, within half an hour. Knock it once and see that the shock arrives.
3. Send the goods. The receiver does not warn when the logger falls silent, because that is normal on a journey.
4. When it comes back into range, the first reading arrives **within half an hour**, and then one every 40 seconds. A journey of ten days takes about 5 hours to come in. If you are in a hurry, read it by USB.

### What it reports

| Name | Meaning |
|---|---|
| `temperature`, `warmest`, `coldest` | °C at the reading, and the limits since the reading before |
| `shock` | the strongest one since the reading before, in g. 0 means nothing above about 6 g |
| `alarm` | yes when a limit was passed since the reading before |
| `reading_age` | how many minutes ago this was measured |
| `stored` | how many readings are still waiting to be sent |
| `sensor_fault` | sent only when a sensor or the memory did not answer |
| `battery_mv`, `charging`, `battery_low` | the battery now |

**Look at `reading_age` before you act on an alarm.** It may have happened days ago.

### Settings

They can be changed on the receiver's web page, from a LoRaWAN gateway and over USB.

| Name | At first | Meaning |
|---|---|---|
| `period_s` | 1800 | Seconds between two stored readings |
| `high_c`, `low_c` | 40, 0 | Alarm above and below, in °C |
| `high_shock_g` | 50 | Alarm above, in g. Anything above 199 counts as 199, where the sensor ends |

What your goods stand depends on them: ask their maker. A crate put down hard can already feel tens of g for a few thousandths of a second.

### Reading everything by USB

1. Connect the logger to a computer, and open the Arduino IDE's Serial Monitor with line ending "New Line".
2. Type `restart`. The logger starts again and the port comes back. If it opens again within ten seconds, all stored readings are printed as a table, the oldest first.
3. Copy the table into a file that ends in `.csv` and open it as a spreadsheet.

`help` lists the other commands. **While the serial port is open, the logger does not measure.** Close it when you are done, and it starts again by itself.

## How it works

- **Shocks.** The sensor compares 800 readings a second by itself, while the processor sleeps. When one differs by about 6 g, it keeps the 10 ms before and the 30 ms after. The program reads them within a twentieth of a second and follows the shock until it is quiet. In our simulation, blows of 4 to 12 ms came out at 94% or more of their real height. **Blows shorter than about 3 ms read too low,** and a second blow in the gap of a few hundredths of a second after the first can be missed.
- **Early readings.** A strong shock is stored at once, but at most every 5 minutes. Weaker or later ones are in the next reading. A temperature that passes a limit is stored at once too.
- **Time.** The logger counts minutes since it was first switched on. It has no clock that runs without the battery, so when the battery was empty or unplugged, older readings look too young by that time. The table marks such places in the column `first_after_start`.
- **Sent or not.** The home receiver answers every reading. What it has not answered is sent again.

The files `trip_log.h`, `trip_watch.h`, `shock_sensor.h` and `flash_chip.h` know nothing about the radio and can be used in other products.

## Battery life

Expect to charge it **after 4 to 6 months**. That is an estimate for a new 1200 mAh battery. It has not been measured.

| Per day | About mAh |
|---|---|
| The shock sensor, always on: 145 µA (200 µA on the Adafruit board) | 3.5 (4.8) |
| Sleeping and looking 20 times a second | 0.7 |
| 48 readings sent, or as many tries when nobody hears it | 0.6 to 1.8 |
| The battery's own loss, taken as 3% a month, and its protection board | 1.1 |
| **Together** | **5.9 to 8.4** |

This counts 85% of the capacity. A cold battery gives less. When it is nearly empty, the logger stops feeling shocks and only stores the temperature. A full charge takes about 13 hours.

## Using a LoRaWAN gateway

You need a LoRaWAN gateway in range and a network server, such as The Things Stack or ChirpStack 4. The firmware is set to India's IN865 band. For another country, change `LORAWAN_REGION` in `config.h`, and check that your antenna and the home receiver's frequency are allowed there. **A logger that crosses a border does not change its band by itself.**

1. Connect the logger by USB and type `show` to see its DevEUI. Register it as an OTAA device, Class A, LoRaWAN 1.0.4 with regional parameters RP002-1.0.4, and then type:
   ```
   joineui 0000000000000000
   appkey  <the 32 digits from the network server>
   link lorawan
   ```
2. Paste [`lorawan/payload_formatter.js`](lorawan/payload_formatter.js) into the network server, for uplinks and downlinks.
3. Make the network server or Boodskap alert you when `alarm` is true.

To change settings, send a downlink on port 1. The logger takes it after its next message.

| JSON, with the formatter | Bytes | What it does |
|---|---|---|
| `{"period_minutes": 60}` | `00 01 A0 38` | Minutes between two readings, 1 to 720 |
| `{"high_c": 30}` | `00 26 3C` | Too warm above 30 °C |
| `{"low_c": 2}` | `00 27 04` | Too cold below 2 °C |
| `{"high_shock_g": 80}` | `00 54 A0 01` | Shock alarm above 80 g |
| `{"link": "receiver"}` | `02` | Go back to the home receiver |

- LoRaWAN does not answer each message. The logger asks the network every 2.5 hours whether it is heard, and keeps readings until it has an answer. After two questions without one, it sends everything since the last answer again, so some readings arrive twice. **A single message that got lost in between is not noticed.** The table over USB has it.
- It keeps within 30 seconds of sending a day, which is The Things Network's fair use limit. At the fastest setting that is roughly 12 stored readings an hour, and fewer over a long distance, so a long journey takes days to come in. A fresh alarm may pass the limit.

## Air freight

We could only read parts of the rules through search results, not the rule books themselves. Ask the airline or a dangerous goods adviser before every shipment.

**What is not cleared, and why it matters**

- **The radio.** A device that sends on a plane needs the approval of the airline, and usually test reports of its radio. This one has none. It has no flight mode, does not know that it is flying, and keeps trying to send. Only pulling the battery's plug stops it, and then it stores nothing.
- **The battery.** Every lithium battery that is shipped needs the UN 38.3 test summary of its maker. Get it from the seller before you buy. The battery holds 4.4 Wh.
- **The logger itself** has passed no test for vibration, pressure, fire or radio noise.

**What we understand of the rules in 2026:** the IATA rules have an exception for data loggers that work during the journey, up to 20 Wh, with tested batteries and no more units than needed. It does not replace the airline's approval for the radio. Loggers that you ship as goods, for example back to you, are lithium batteries contained in equipment (UN 3481) with their own packing rules.

By road, rail and sea the rules are different and often simpler. Ask the carrier there too.

## Limits and cautions

- **No certificate and no calibration.** Medicine, vaccines and food often need a recorder that meets a standard such as EN 12830, with a calibration certificate. This one does not.
- **Not for frozen goods.** The battery gets weak in the cold and must never be charged below 0 °C or above 45 °C. Let the logger come to room temperature before you charge it.
- **Heat.** A closed truck in the sun can pass 60 °C. That is too much for the battery, and PETG softens not far above it. Do not use it there.
- **How hard a blow it stands.** In a simulation at 60 °C, the case and the battery's walls held twice the load of a 100 g shock in a good print. A poor print could break at half that load. No print has been dropped. After a hard fall, open it and look at the battery.
- **Battery.** Never use a swollen, dented or unprotected battery. Do not charge it in a parcel, or without anybody near. The logger must not travel with explosive, flammable or gas-filled goods.
- **It misses things.** It cannot tell who dropped the goods or where, whether they broke, or whether they stood upside down. Slow pressure and long shaking below 6 g are not noticed.
- **Tell people.** Those who carry, store and receive the goods should know that a logger is with them. Do not use it to watch people in secret. A receiver in range shows when the goods come and go.
- **Privacy.** Readings to the home receiver are signed, so they cannot be forged without your key, but they are not encrypted. LoRaWAN encrypts them. Whoever has the logger can read all its stored readings by USB.
- **Water.** The case has open slots. It is not made for rain.
- **Radio rules.** The home link uses 865.4 MHz, in India's licence-exempt 865 to 868 MHz band. Other countries have other rules, also on the way.

## Packaging

![The open box from above, with the shipment logger and its parts in their thermocol pockets](docs/images/packaging_open.png)

A snug cardboard box, 180 x 130 x 85 mm inside, with pockets cut from flat thermocol (EPS) sheets. [`packaging`](packaging) has the cutting files, full-size paper patterns and a packing guide, with notes on sending the battery. It is a design: nothing has been cut or drop-tested yet.

## To make this a product

**Untested so far:** the print, the wiring, the circuit board, the program on real sensors, the measured shocks, the battery life, the radio range from inside a truck, and every journey.

- **Compare the shocks with a calibrated sensor** on a drop table, and the temperature with a calibrated thermometer. We could not open the ADXL375's datasheet: its registers come from published drivers, and the 6 g starting point is worked out from them.
- **A flight mode,** set by the user and by a sensor that knows it is flying, and the radio tests an airline asks for (RTCA DO-160 is a usual one).
- **A clock with its own supply,** so that ages stay right when the battery is empty, and a real date in the table.
- **A satellite position,** if you need to know where it happened.
- **One circuit board with its own certified radio module** in place of the two bought boards on [ours](#circuit-board). That would make the logger much smaller. A lower-power sensor that wakes the ADXL375 could double the battery life.
- **A sealed case with a membrane** over the temperature sensor.
- **Its own secret key for each unit,** in place of the one in `config.h`, and signed readings if they are to count as proof.
- **Standards to look at:** EN 12830 and EN 13486 for temperature recorders, ISTA and ASTM D4169 for transport tests, IEC 62133-2 and UN 38.3 for the battery.
- **Approvals to look at in India:** WPC equipment type approval for the radio, and BIS certification for the lithium cell (IS 16046). Other countries have their own, such as CE and FCC. Check the current rules with a test laboratory.

## In this repository

| Folder | What is in it |
|---|---|
| [`firmware/shipment_logger`](firmware/shipment_logger) | The program. `sensor_node.h` and `sensor_link.h` are shared with other sensor products and come from the [receiver's repository](https://github.com/boodskap/lora-receiver) |
| [`lorawan`](lorawan) | Payload formatter for The Things Stack and ChirpStack |
| [`hardware`](hardware) | STL, 3MF and STEP files, and the parametric source. [`hardware/pcb`](hardware/pcb) is the circuit board: KiCad project, files to order it, and `board.py`, which made it |
| [`docs`](docs) | Wiring diagram and pictures |
| [`tests`](tests) | Checks that need no hardware: `tests/run.sh` |
| [`packaging`](packaging) | Cardboard box and thermocol insert: cutting files, paper patterns and the packing guide |

## License

[MIT](LICENSE). The program uses [RadioLib](https://github.com/jgromes/RadioLib), which has the MIT license too.
