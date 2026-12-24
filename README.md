# PopStatus custom firmware

| | |
|---|---|
| Knight Rider | ![Knight Rider](docs/effects/knight-rider.gif) |
| Boss fight | ![Boss fight](docs/effects/boss-fight.gif) |
| Space Invaders | ![Space Invaders](docs/effects/space-invaders.gif) |
| Matrix rain | ![Matrix rain](docs/effects/matrix-rain.gif) |
| Shield recharge | ![Shield recharge](docs/effects/shield-recharge.gif) |
| Aurora | ![Aurora](docs/effects/aurora.gif) |

Those are recorded from the bar itself. [See all the effects](docs/effects.md)

**Installing takes about a minute in your browser, no cable needed: [how to install](#installing)**

My own firmware for the BIQU PopStatus LED bar (the ESP32-C3 one with 27 LEDs). I wanted more lighting options than the stock firmware has, so I wrote this. It reads the status of a Klipper printer through Moonraker. I run it with a Snapmaker U1 and haven't tried other printers.

Not made by or connected to BIQU / BigTreeTech. Their original firmware and case files are [on their GitHub](https://github.com/bigtreetech/PopStatus). None of their code or files are in this repo.

## What it does
- 66 [effects](#the-effects).
- Live band: the left of the bar follows the drums, the middle follows the other instruments and the right follows the cymbals. It listens through the microphone, or you can open `/music` on your PC or phone, pick an mp3 and it follows the song instead. The browser plays and analyses the song and only sends three loudness numbers to the bar; the song never goes to the PopStatus.

  ![Live band](docs/effects/live-band.gif)

- Each printer state (offline, idle, heating, printing, paused, complete, error) gets its own effect, colours, speed and brightness.
- "Always on" mode to keep one effect running no matter what the printer is doing.
- Three in one: the bar splits into three parts and each part runs its own effect. Pick them yourself or press Random 3. Each part can also follow the bass, mids or highs of the music.
- Two effects follow the print. Pick Race start for Heating: each red light is a fifth of the way to temperature, then it's lights out when the print starts.

  ![Race start](docs/effects/race-start.gif)

  Pick Boss fight for Printing: the boss loses health as the print goes, then blows up when it is done.

  ![Boss fight](docs/effects/boss-fight.gif)

- Demo mode steps through every effect on its own, one every 2 seconds.
- The light can turn itself off after a print finishes. Set how many minutes on the Setup tab (0 = never). It works in Follow printer mode, and the next print turns it back on.
- A setting to only light the first N LEDs and leave the rest off.
- Any effect can react to sound, so it gets brighter and dimmer with the noise in the room.
- Settings page at `http://popstatus.local` with a live view of the bar at the top, effects as tiles and changes applied as you make them, a simple one-tap page for your phone at `/quick`, and a button to find printers on your network.
- Installs and updates over Wi-Fi from the browser.

## The effects
**Basic**: solid, breathing, flashing, flowing, marquee, colour cycle, rainbow, progress bar, sound reactive

![Rainbow](docs/effects/rainbow.gif)

**Sci-fi**: Knight Rider, Cylon eye, flux capacitor, lightsaber, warp core, tractor beam, HAL 9000, Tron light cycles, Matrix rain, red alert, arc reactor, hyperspace jump, portal, teleporter, proton pack, KITT voice, ghost detector, self-destruct, five tones, police box

![Tron light cycles](docs/effects/tron-light-cycles.gif)

**Vehicles**: ambulance, police, fire engine, hazard lights, turn signal, tow truck beacon

![Tow truck beacon](docs/effects/tow-truck-beacon.gif)

**Cosy**: candle, campfire, lava lamp, lighthouse, neon sign, heartbeat

![Campfire](docs/effects/campfire.gif)

**Nature**: aurora, ocean waves, thunderstorm, rain, snowfall, sunrise

![Ocean waves](docs/effects/ocean-waves.gif)

**Party**: Christmas lights, Halloween, fireworks, disco, strobe, twinkling stars

![Fireworks](docs/effects/fireworks.gif)

**Fun**: comet, meteor shower, bouncing ball, Pac-Man, sonar, plasma

![Pac-Man](docs/effects/pac-man.gif)

**Games**: race start, star power, shield recharge, Space Invaders, boss fight

![Space Invaders](docs/effects/space-invaders.gif)

**Music**: live band

![Live band](docs/effects/live-band.gif)

Every one of them is on [the effects page](docs/effects.md). Strobe and the fast flashing ones (police, hazard lights, star power, self-destruct) can bother people who are sensitive to flashing lights.

## Microphone: local only
The microphone never records anything and never sends anything online. Everything stays on the device.

I added this section because I wasn't sure what the original firmware does with the microphone, and I didn't want to have to wonder about my own.

- It is only used to measure how loud the room is. Each chunk of sound is turned into one loudness number and then thrown away.
- No audio is saved, not in memory and not in flash.
- No audio, and no loudness values, are sent over the network. The settings page and the API don't expose anything from the mic.
- The firmware doesn't connect to the internet at all. The only things it talks to are your printer and your own network (the settings page, and a printer scan on your local network).
- This is enforced in the code, not just promised: the only connections it can open are to private network addresses (10.x, 172.16-31.x, 192.168.x). A public IP or a website name is refused, so it can't be pointed at the internet, even by mistake.

You can check this in `micUpdate()` in `src/main.cpp`.

## Installing
All in your browser, no cable needed. The PopStatus has to be on your Wi-Fi already.

1. Download [popstatus_custom_firmware.bin](https://github.com/ladbeige/popstatus-custom/releases/latest/download/popstatus_custom_firmware.bin).
2. Open your PopStatus page, go to **Settings**, find **Firmware Update** and press **Select .bin file**.
3. Pick the file. Leave it plugged in for about 10 seconds while it restarts, then refresh the page.

It copies your Wi-Fi and printer from the original firmware, so it should reconnect by itself. If the page doesn't come back, try http://popstatus.local. If you see a Wi-Fi network called "PopStatus-Setup", connect to it and open http://192.168.4.1 to set the Wi-Fi again.

**Updating later:** the same, but the button is on the **Setup** tab (**Device** in 1.4). Your settings stay.

**Going back to the original:** [download the original firmware from BIGTREETECH](https://github.com/bigtreetech/PopStatus/raw/c2bbf43/Firmware/v1.0.0/pop_status_v1.0.0.bin) and upload it on the **Setup** tab.

I tested both ways with the original V1.0.0.

<details>
<summary>If it ever stops starting: put it back over USB</summary>

Use a USB data cable. You need Python, and COMPORT is the port the PopStatus shows up as. This works with either file.

    python -m pip install esptool
    esptool --chip esp32c3 --port COMPORT erase-region 0xc000 0x2000
    esptool --chip esp32c3 --port COMPORT write-flash 0x10000 popstatus_custom_firmware.bin

</details>

## Building
Install [PlatformIO](https://platformio.org) and run `pio run`. The result is in `.pio/build/popstatus/firmware.bin`.

## Pins on the board
I got these by looking at the stock firmware.

| What | Pin |
|---|---|
| LED data | GPIO5 |
| Mic chip (ES8311) I2C | SDA 2, SCL 3 |
| I2S | MCLK 0, BCK 1, WS 4, DOUT 7, DIN 10 |

## State of things
Works on my PopStatus with my U1. The mic sensitivity may need adjusting. Use it at your own risk.
