# 🌅 Golden Light Meter 🌅

A film photography light meter that checks the weather, points a needle at the right exposure, and wiggles when golden hour starts.

My goal was to make a tool that gives the settings for film photography instantly and seamlessly. Most non-professional photographers won't remember the Sunny 16 rule, so instead of guessing, the meter tells you right away and catches the best light of the day. I designed it like an old handheld light meter because I love the retro dial and needle, and wanted motion and interaction instead of just a digital screen.

Blog post: [Tangible Notification System: Golden Light Meter](https://glossy-frame-d4e.notion.site/mod-4-4306d5e59d39805c8d37db4d8bbc62b1?source=copy_link)

![Golden Light Meter demo](media/demo.gif)

## How it works

Every 15 minutes, the ESP32 gets the sunlight, cloud cover, sunrise and sunset from Open-Meteo, a free weather API. It picks a Sunny 16 zone, moves the servo needle to it on the dial, and shows the full exposure setting on the screen.

## What you need 

- ESP32 LilyGO T-Display 
- SG90 micro servo
- USB-C cable
- 3D printed parts from `cad/` (meter body, dial, needle, 2 button plungers)
- Arduino IDE with ESP32 board support (esp32 by Espressif)
- TFT_eSPI, ESP32Servo and ArduinoJson libraries

## Setup and Assembly

Wire the servo to the ESP32:
 
- Orange to GPIO 13
- Red to 5V
- Brown to GND
 
Print the parts, with the needle upside down so the shaft hole doesn't fill with support.
 
Put the servo and the ESP32 in their pockets inside the body, glue the dial into the pocket on the front, and push the plungers into the button holes. Leave the needle off for now. It goes on after uploading so it lines up with the dial (step 5 below).

## Running It

1. Download the project folder and open `code/light_meter.ino` in the Arduino IDE.
2. Set up TFT_eSPI for the T-Display: in `User_Setup_Select.h`, use `Setup25_TTGO_T_Display.h` instead of the default `User_Setup.h`.
3. Add your WiFi name and password at the top of the sketch.
4. Select LilyGo T-Display as the board, set the upload speed to 115200, and upload.
5. Press the demo button and push the needle onto the servo so it points at DARK when the screen says DARK.
 
## Using it
 
- The needle points to DARK, f/4 SUNSET, f/5.6 GLOOMY, f/8 CLOUDY, f/11 HAZY or f/16 SUNNY. More clouds means a darker zone.
- The screen shows the f-stop, shutter speed, cloud cover, light level and a countdown to golden hour.
- At golden hour (the hour after sunrise and before sunset), the needle swings across the gold band and the screen turns gold.
- ISO button (GPIO 0): change the ISO to match your film (100, 200, 400 or 800).
- Demo button (GPIO 35): shows how the meter works by stepping through every zone, including the golden hour wiggle.
 
## Acknowledgment 
 
- The Sunny 16 rule is a widely known film photography guideline and not something I created. I used it for the meter's zones and shutter speeds.
- Weather data from [Open-Meteo](https://open-meteo.com/).
- AI acknowledgment: Claude (Anthropic), Claude Opus 5.5

I used Claude to help write some parts of the code and debug. I tested and edited everything, and I made the design decisions. More detail is in the blog post.
