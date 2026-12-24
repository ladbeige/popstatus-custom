# PopStatus custom firmware

My own firmware for the BIQU PopStatus LED bar (the ESP32-C3 one with 27 LEDs). I wanted more lighting options than the stock firmware has, so I wrote this. It reads the status of a Klipper printer through Moonraker. I run it with a Snapmaker U1 and haven't tried other printers.

Not made by or connected to BIQU / BigTreeTech. Their original firmware and case files are here: https://github.com/bigtreetech/PopStatus. None of their code or files are in this repo.

## What it does
- 56 effects. The stock ones (solid, breathing, flashing, flowing, marquee, colour cycle, rainbow, progress bar, sound reactive) plus Knight Rider, Cylon, flux capacitor, lightsaber, warp core, tractor beam, HAL 9000, Tron, Matrix rain, red alert, arc reactor, hyperspace jump, portal, teleporter and proton pack. Then 30 more for everyday use: ambulance, police, fire engine, hazard lights, turn signal, tow truck beacon, lighthouse, candle, campfire, lava lamp, aurora, ocean waves, thunderstorm, rain, snowfall, sunrise, heartbeat, Christmas lights, Halloween, fireworks, disco, strobe, twinkling stars, comet, bouncing ball, Pac-Man, neon sign, sonar, plasma and meteor shower, plus Live band. Strobe and the fast flashing ones (police, hazard lights) can bother people who are sensitive to flashing lights.
- Live band: the left of the bar follows the drums, the middle follows the other instruments and the right follows the cymbals. It listens through the microphone, or you can open `/music` on your PC or phone, pick an mp3 and it follows the song instead. The browser plays and analyses the song and only sends three loudness numbers to the bar; the song never goes to the PopStatus.
- Each printer state (offline, idle, heating, printing, paused, complete, error) gets its own effect, colours, speed and brightness.
- "Always on" mode to keep one effect running no matter what the printer is doing.
- Three in one: the bar splits into three parts and each part runs its own effect. Pick them yourself or press Random 3. Each part can also follow the bass, mids or highs of the music.
- Demo mode steps through every effect on its own, one every 2 seconds.
- The light can turn itself off after a print finishes. Set how many minutes on the Setup tab (0 = never). It works in Follow printer mode, and the next print turns it back on.
- A setting to only light the first N LEDs and leave the rest off.
- Any effect can react to sound, so it gets brighter and dimmer with the noise in the room.
- Settings page at `http://popstatus.local` with a live view of the bar at the top, effects as tiles and changes applied as you make them, a simple one-tap page for your phone at `/quick`, and a button to find printers on your network.
- You can upload new firmware from the settings page.

## Microphone: local only
The microphone never records anything and never sends anything online. Everything stays on the device.

I added this section because I wasn't sure what the original firmware does with the microphone, and I didn't want to have to wonder about my own. I haven't claimed anything about the stock firmware, I just made sure this one is clear.

- It is only used to measure how loud the room is. Each chunk of sound is turned into one loudness number and then thrown away.
- No audio is saved, not in memory and not in flash.
- No audio, and no loudness values, are sent over the network. The settings page and the API don't expose anything from the mic.
- The firmware doesn't connect to the internet at all. The only things it talks to are your printer and your own network (the settings page, and a printer scan on your local network).
- This is enforced in the code, not just promised: the only connections it can open are to private network addresses (10.x, 172.16-31.x, 192.168.x). A public IP or a website name is refused, so it can't be pointed at the internet, even by mistake.

You can check this in `micUpdate()` in `src/main.cpp`.

## Installing
Back up the original firmware first so you can go back:

    python -m pip install esptool
    esptool --chip esp32c3 --port COMPORT read-flash 0 0x400000 stock-backup.bin

Then flash this one. This only writes the app, so your Wi-Fi settings stay:

    esptool --chip esp32c3 --port COMPORT erase-region 0xc000 0x2000
    esptool --chip esp32c3 --port COMPORT write-flash 0x10000 releases/popstatus_custom_firmware.bin

On the first start it copies the Wi-Fi and printer address from the stock firmware, so it should reconnect by itself. If it has nothing to copy it makes a Wi-Fi network called "PopStatus-Setup"; connect to it and open http://192.168.4.1.

To go back to the original: `esptool --chip esp32c3 --port COMPORT write-flash 0 stock-backup.bin`

After that you can update it from the Device tab on the settings page.

## Building
Install [PlatformIO](https://platformio.org) and run `pio run`. The result is in `.pio/build/popstatus/firmware.bin`.

## Pins on the board
I got these by looking at the stock firmware.

| What | Pin |
|---|---|
| LED data | GPIO5 |
| Mic chip (ES8311) I2C | SDA 2, SCL 3 |
| I2S | MCLK 0, BCK 1, WS 4, DOUT 7, DIN 10 |

The flash layout is the same as the stock one.

## State of things
Works on my PopStatus with my U1. The mic sensitivity may need adjusting. Use it at your own risk.
