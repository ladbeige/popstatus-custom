# PopStatus custom firmware

My own firmware for the BIQU PopStatus LED bar. 66 light effects, and it shows what your Klipper printer is doing.

| | |
|---|---|
| Knight Rider | ![Knight Rider](docs/effects/knight-rider.gif) |
| Boss fight | ![Boss fight](docs/effects/boss-fight.gif) |
| Space Invaders | ![Space Invaders](docs/effects/space-invaders.gif) |
| Matrix rain | ![Matrix rain](docs/effects/matrix-rain.gif) |
| Race start | ![Race start](docs/effects/race-start.gif) |
| Live band | ![Live band](docs/effects/live-band.gif) |
| Ocean waves | ![Ocean waves](docs/effects/ocean-waves.gif) |
| Pac-Man | ![Pac-Man](docs/effects/pac-man.gif) |

**[See all the effects](docs/effects.md)** (recorded from the bar itself)

## Install
All in your browser, no cable needed. Your PopStatus has to be on your Wi-Fi already.

1. Download [popstatus_custom_firmware.bin](https://github.com/ladbeige/popstatus-custom/releases/latest/download/popstatus_custom_firmware.bin).
2. Open your PopStatus page (its IP address, the same page you set it up on). Go to **Settings**, **Firmware Update**, **Select .bin file**.
3. Pick the file, leave it plugged in for about 10 seconds, then refresh the page.

It copies your Wi-Fi and printer over, so it should reconnect by itself.

**If the page doesn't come back:** try http://popstatus.local, or look up the PopStatus IP address in your router. If you see a Wi-Fi network called "PopStatus-Setup" instead, connect to it and open http://192.168.4.1. That address is the same for everyone and only works on that network.

**Updating:** same steps, but the button is on the **Setup** tab. Your settings stay.

**Going back to the original:** download [BIGTREETECH's original firmware](https://github.com/bigtreetech/PopStatus/raw/c2bbf43/Firmware/v1.0.0/pop_status_v1.0.0.bin) and upload it on the **Setup** tab.

## What it does
- A different effect, colour, speed and brightness for each thing the printer does, or one effect all the time.
- Race start follows the heating and Boss fight follows the print.
- Split the bar in three with an effect on each part.
- Any effect can react to sound. Live band follows music in the room, or an mp3 you pick at `/music`.
- Can turn itself off after a print.
- A Back to defaults button on the **Setup** tab. It keeps your Wi-Fi and printer.
- A simple page for your phone at `/quick`.

Some effects flash fast (strobe, police, hazard lights, star power, self-destruct) and can bother people who are sensitive to flashing lights.

## Microphone
It only measures how loud the room is. Nothing is recorded, saved or sent. The firmware never connects to the internet, only to your printer and your own network.

## Good to know
I run it with a Snapmaker U1 and haven't tried other printers. Use it at your own risk. Not made by or connected to BIQU / BigTreeTech, and none of their code or files are in this repo.

<details>
<summary>Optional: building it yourself, pins, and USB rescue</summary>

You don't need this to install it. To build it yourself, install [PlatformIO](https://platformio.org) and run `pio run`. The result is in `.pio/build/popstatus/firmware.bin`.

ESP32-C3, 27 LEDs on GPIO5. Mic chip (ES8311): I2C SDA 2, SCL 3, I2S MCLK 0, BCK 1, WS 4, DOUT 7, DIN 10.

If it ever stops starting, use a USB data cable. You need Python, and COMPORT is the port the PopStatus shows up as.

    python -m pip install esptool
    esptool --chip esp32c3 --port COMPORT erase-region 0xc000 0x2000
    esptool --chip esp32c3 --port COMPORT write-flash 0x10000 popstatus_custom_firmware.bin

</details>
