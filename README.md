# Mariunder Eyes - ESP32-C6 Animated Eyes Project

An interactive animated eye display featuring 18 emotions, motion detection, audio feedback, and power management for ESP32-C6.

## Features

- **18 Different Emotions**: Normal, Happy, Angry, Sad, Surprised, Sleepy, Scared, Furious, Excited, Disappointed, Confused, Curious, Bored, Worried, Annoyed, Suspicious, Skeptical, Frustrated
- **Smooth Transitions**: Parametric eye animations with easing functions
- **Motion Detection**: Shake detection triggers angry emotions; a hard shake makes the eyes dizzy first
- **Touch**: Tap, pat (0.6–2s), long press (2s) and very long press (4s, manual sleep) via TTP223 capacitive touch sensor, with on-screen feedback while held
- **Inertia & Tilt**: Eyes lag and swing when the device is rotated, and drift to the low side when it is tilted
- **Cute Details**: Eye sparkle highlights, "^ ^" happy eyes, petting squint, double blinks, springy gaze, squash & stretch, happy/excited bounce, yawning and "Zzz" when sleepy
- **Dancing to Music**: In MP3 mode the eyes pulse with the beat of the track
- **Mood**: Pats and gentle handling make happy moods more likely, shaking makes grumpy ones more likely (remembered through deep sleep)
- **Audio Synchronization**: MP3 playback for each emotion and event
- **Power Management**: Automatic sleep after 30s idle, deep sleep after 60s
- **Wake-on-Motion/Touch**: ESP32-C6 wakes from deep sleep on motion (MPU6050 INT) or touch (TTP223)
- **Random Behavior**: Automatic emotion changes, blinking, and eye movement

## Hardware Requirements

### Components

1. **ESP32-C6 Supermini**
   - Microcontroller with I2C, UART, and deep sleep support

2. **GME 12865-50 (SSD1306 128x64 OLED Display)**
   - I2C interface (0x3C address)
   - VCC: 3.3V or 5V
   - GND: Ground
   - SCL: I2C clock
   - SDA: I2C data

3. **MPU6050 Accelerometer/Gyroscope**
   - I2C interface (0x68 address)
   - VCC: 3.3V or 5V
   - GND: Ground
   - SCL: I2C clock
   - SDA: I2C data
   - INT: Interrupt output

4. **TTP223 Capacitive Touch Sensor**
   - Digital output (HIGH = touched)
   - VCC: 3.3V
   - GND: Ground
   - OUT: GPIO3

5. **MP3-TF-16P Audio Module**
   - Serial interface (9600 baud)
   - VCC: 5V
   - GND: Ground
   - RX: Receive data (connects to ESP32 GPIO7)
   - TX: Transmit data (connects to ESP32 GPIO6)
   - SPK+/SPK-: Speaker output
   - MicroSD card slot

6. **Speaker** (8Ω, 0.5-3W)

7. **MicroSD Card** (formatted FAT32)

### Wiring Diagram

```
ESP32-C6 Pin Connections:
┌─────────────────┬──────────────────┬─────────────────┐
│ ESP32-C6 Pin    │ Component        │ Notes           │
├─────────────────┼──────────────────┼─────────────────┤
│ GPIO0 (SCL)     │ OLED SCL         │ I2C Clock       │
│ GPIO0 (SCL)     │ MPU6050 SCL      │ I2C Clock       │
│ GPIO1 (SDA)     │ OLED SDA         │ I2C Data        │
│ GPIO1 (SDA)     │ MPU6050 SDA      │ I2C Data        │
│ GPIO2           │ MPU6050 INT      │ Motion Int      │
│ GPIO3           │ TTP223 OUT       │ Touch Input     │
│ GPIO5           │ Audio ADC Input  │ DAC_L from DFP  │
│ GPIO6 (RX)      │ MP3 Module TX    │ UART RX         │
│ GPIO7 (TX)      │ MP3 Module RX    │ UART TX         │
│ 3.3V            │ OLED VCC         │ Power           │
│ 3.3V            │ MPU6050 VCC      │ Power           │
│ GND             │ All GND pins     │ Common Ground   │
│ 5V              │ MP3 Module VCC   │ 5V Power        │
└─────────────────┴──────────────────┴─────────────────┘

I2C Bus (Shared):
  - Pull-up resistors: 4.7kΩ on SCL and SDA (may be built-in)
  - Clock speed: 100kHz for the boot-time bus scan, then 400kHz (fast mode) for smooth animation
  - Two devices: OLED (0x3C) and MPU6050 (0x68)

Speaker Connection:
  - Connect 8Ω speaker to MP3 module SPK+ and SPK- terminals
  - Optional: Add 100μF capacitor in series for better audio quality
```

## Software Requirements

### Arduino IDE Setup

1. **Install Arduino IDE** (version 2.0 or later)
   - Download from: https://www.arduino.cc/en/software

2. **Install ESP32 Board Support**
   - In Arduino IDE, go to File → Preferences
   - Add to "Additional Board Manager URLs":
     ```
     https://espressif.github.io/arduino-esp32/package_esp32_index.json
     ```
   - Go to Tools → Board → Boards Manager
   - Search for "esp32" and install "esp32" by Espressif (version 2.0.x or later)
   - Select Board: "ESP32C6 Dev Module"

3. **Install Required Libraries**
   - Go to Tools → Manage Libraries
   - Install the following:
     - **U8g2** by olikraus (for OLED display)
     - **MPU6050** from I2Cdevlib by Jeff Rowberg / Electronic Cats (provides `MPU6050.h` and `I2Cdev.h`)
     - **Kalman Filter Library** by Kristian Lauszus (TKJ Electronics)
     - **DFRobotDFPlayerMini** by DFRobot (for MP3 module)

### Board Configuration

In Arduino IDE, configure these settings:
```
Board: "ESP32C6 Dev Module"
Upload Speed: "921600"
USB CDC On Boot: "Enabled"
USB Mode: "Hardware CDC and JTAG"
Flash Mode: "QIO 80MHz"
Flash Size: "4MB (32Mb)"
Partition Scheme: "Default 4MB with spiffs"
PSRAM: "Disabled"
```

## MicroSD Card Setup

### Folder Structure

Prepare a MicroSD card (FAT32 format) with this structure:

```
SD Card Root:
├── 01/                    # Emotion sounds (played on random emotion changes)
│   ├── 001.mp3           # Normal        (enum index 0)
│   ├── 002.mp3           # Happy         (enum index 1)
│   ├── 003.mp3           # Angry         (enum index 2)
│   ├── 004.mp3           # Sad           (enum index 3)
│   ├── 005.mp3           # Surprised     (enum index 4)
│   ├── 006.mp3           # Sleepy        (enum index 5)
│   ├── 007.mp3           # Scared        (enum index 6)
│   ├── 008.mp3           # Furious       (enum index 7)
│   ├── 009.mp3           # Excited       (enum index 8)
│   ├── 010.mp3           # Disappointed  (enum index 9)
│   ├── 011.mp3           # Confused      (enum index 10)
│   ├── 012.mp3           # Curious       (enum index 11)
│   ├── 013.mp3           # Bored         (enum index 12)
│   ├── 014.mp3           # Worried       (enum index 13)
│   ├── 015.mp3           # Annoyed       (enum index 14)
│   ├── 016.mp3           # Suspicious    (enum index 15)
│   ├── 017.mp3           # Skeptical     (enum index 16)
│   └── 018.mp3           # Frustrated    (enum index 17)
├── 02/                    # User playlist (MP3 mode: single tap, then tilt to pick)
│   ├── 001.mp3           # User track 1
│   ├── 002.mp3           # User track 2
│   └── ...               # Track count is read from the module at startup (assumes 10 if it can't)
└── 03/                    # System sounds
    ├── 001.mp3           # Sleep transition
    ├── 002.mp3           # Enter MP3 mode (single tap)
    ├── 003.mp3           # Enter volume mode (long press 2s)
    ├── 004.mp3           # Volume test tone (played on each volume step)
    ├── 005.mp3           # Shake reaction (angry sound, distinct from folder 01)
    └── 006.mp3           # Exit MP3 mode or volume mode
```

### MP3 File Requirements

- **Format**: MP3 (CBR recommended, avoid VBR)
- **Bitrate**: 128kbps or lower
- **Sample Rate**: 44.1kHz or 22.05kHz
- **File Naming**: Exactly 3 digits (001, 002, etc.)
- **Folder Naming**: Exactly 2 digits (01, 02, etc.)
- **Duration**: Keep emotion sounds under 5 seconds for best experience

### Creating Audio Files

You can use any audio editor (Audacity, Adobe Audition, etc.) to create short sound effects:
- Emotion sounds: Match the emotion (happy laugh, sad sigh, angry grunt, etc.)
- Tap sounds: Short beeps or clicks
- Sleep sound: Gentle fade-out or yawn sound

## Installation

1. **Clone or Download** this repository

2. **Wire the hardware** according to the wiring diagram above

3. **Prepare the MicroSD card** with MP3 files as described

4. **Insert MicroSD card** into the MP3-TF-16P module

5. **Open** `mariunder_eyes.ino` in Arduino IDE

6. **Select** the correct board and port:
   - Tools → Board → ESP32C6 Dev Module
   - Tools → Port → (select your ESP32-C6 port)

7. **Upload** the sketch to your ESP32-C6

8. **Open Serial Monitor** (115200 baud) to see debug output

## Usage

### Basic Operation

Once powered on, the eyes will:
1. Initialize all components (watch Serial Monitor for status)
2. Open the eyes from closed, like waking up, then blink (every 2–5s, sometimes a double blink) and look around (every 1–4s)
3. Change emotions randomly every 15 seconds
4. Play corresponding MP3 files for each emotion
5. When picked up after resting for 5s, react with a surprised/happy/curious/excited face
6. When tilted, let the eyes drift towards the lower side (they re-centre if it stays tilted for ~20s)

### Interactions

**Shake Detection:**
- Shake the device to trigger angry/furious emotion
- A hard shake shows dizzy spiral eyes for 1.5s first, then angry
- Plays dedicated shake sound (`03/005.mp3`) — distinct from the regular emotion sounds in folder 01
- Eyes buzz/vibrate for the duration of the sound; no emotion changes during playback
- 10s cooldown between shake reactions
- Resets power idle timer
- Lowers the mood (more grumpy random emotions for a few minutes)

**Tap (TTP223 Touch Sensor):**
- **While held**: the eyes squint happily ("^ ^", being petted); at 2s they blink (let go now for volume mode); from 3s the screen dims (keep holding to sleep at 4s)
- **Pat (release after 0.6–2s)**: happy face + happy sound, raises the mood. In MP3/volume mode it counts as a single tap
- **Single tap (under 0.6s)**: Enters MP3 mode to pick a track from folder 02; plays entry sound (`03/002.mp3`)
  - The menus work like a joystick: the way you hold the device when the menu opens counts as "level". Tilt it 15° right or left for one step; keep it tilted to repeat; come back towards level for the next step
  - A tilt meter along the bottom shows how far it is tilted: the knob moves towards the step marks, the bar fills, and the arrow at that end lights up when a step happens
  - The selected track is shown large in the middle with the previous/next track numbers either side (what tilting left/right will pick). On opening nothing is selected: tilt right for the first track, left for the last
  - After picking, hold the device level: a ▶ appears and the card's bottom edge fills up; the track plays when it is full (~1.2s). Tilting again cancels the countdown
  - While a track is playing, tilting does nothing
  - The eyes come back during playback and pulse with the music, above the waveform
  - Single tap during playback: cancels the current track and returns to track selection
  - Single tap while idle in MP3 mode: exits mode
- **Long press (2s, then release)**: Enters volume control mode — tilt right = louder, left = quieter, same tilt meter as MP3 mode; plays entry sound (`03/003.mp3`)
  - 16 levels (0–15, DFPlayer volume 0–30 in steps of 2), shown as a number, rising bars and a percentage; the changed bar blinks on each step
  - Each volume step plays a test tone (`03/004.mp3`) at the new volume level
  - Single tap exits volume mode
- Both modes auto-exit after 45 seconds without tilting
- After a track finishes (or a shake stops it), MP3 mode exits back to the eyes
- **Very long press (4s, while held)**: Manual sleep — sleepy eyes + sleep sound (`03/001.mp3`), display off, then deep sleep

**Power Management:**
- After 30 seconds of no motion: a yawn (big stretch + sleep sound), then the eyes slowly droop, the screen dims and little "Zzz" float up
- After 60 seconds total: Enters deep sleep mode (sleepy eyes, display off after 2.5s, sleep 5s later)
- Before deep sleep the MP3 module is put in standby and the MPU6050 gyros are switched off (only the accelerometer stays on for wake-on-motion)
- Moving, shaking or touching before the chip sleeps cancels it and the eyes wake up with a double blink
- A track playing in MP3 mode counts as activity, so the device never sleeps mid-song
- Wake from deep sleep: Shake the device (MPU6050 motion interrupt) or touch the TTP223

### Serial Monitor Commands

The Serial Monitor (115200 baud) displays:
- Component initialization status
- I2C device scan results
- Emotion changes
- Motion events (shake, tap)
- Power state transitions
- Wake-up source on restart

## Troubleshooting

### Display Issues

**Problem:** Display not working or showing garbage
- Check I2C connections (SDA=GPIO1, SCL=GPIO0)
- Verify 3.3V power supply
- Run I2C scan in Serial Monitor (should show 0x3C)
- Try lowering I2C clock speed in code: `Wire.setClock(50000);`

**Problem:** Display flickers
- Add 100nF ceramic capacitors near VCC/GND pins
- Shorten I2C wires
- Add 4.7kΩ pull-up resistors on SDA and SCL

### Motion Sensor Issues

**Problem:** MPU6050 not detected
- Check I2C connections (same bus as display)
- Verify power supply (3.3V or 5V)
- Run I2C scan (should show 0x68)
- Check INT pin connection to GPIO2

**Problem:** Too sensitive or not sensitive enough
- Adjust `_shakeThreshold` in `MotionManager.h` (default: 0.8g spike above the smoothed baseline)
- Adjust `_motionThreshold` in `MotionManager.h` (default: 0.12g deviation from the ~1g gravity baseline)
- Adjust `_gyroMotionThreshold` in `MotionManager.h` (default: 15°/s of rotation)

**Problem:** False tap detections
- Taps come from the TTP223 touch sensor; adjust `_touchDebounceTime` / `_longPressThreshold` in `TouchSensorManager.h`
- Check the TTP223 is not picking up the speaker cable or a nearby hand

### Audio Issues

**Problem:** MP3 module not responding
- Check serial connections (TX→RX, RX→TX crossed correctly)
- Verify 5V power supply (not 3.3V!)
- Check baud rate (9600)
- Try different TX/RX pins if needed

**Problem:** No sound from speaker
- Check speaker connection to SPK+ and SPK-
- Verify MicroSD card is inserted and formatted as FAT32
- Check file naming: must be exactly 001.mp3, 002.mp3, etc.
- Check folder naming: must be exactly 01, 02, 03
- Test with known-good MP3 files
- Adjust volume: modify `_dfPlayer.volume(25)` in `AudioManager.h` (range: 0-30)

**Problem:** Audio playback skips or stutters
- Use lower bitrate MP3s (128kbps or less)
- Use CBR (Constant Bit Rate) instead of VBR
- Use smaller file sizes
- Check power supply (inadequate power can cause issues)

### Power Management Issues

**Problem:** Not entering sleep mode
- Ensure no continuous motion near sensor
- Check idle timers in `PowerManager.h`:
  - `_sleepyTimeout` (default: 30000ms)
  - `_deepSleepTimeout` (default: 60000ms)

**Problem:** Won't wake from deep sleep
- Verify MPU6050 INT pin connected to GPIO2
- Check `enableWakeInterrupt()` configuration
- Ensure motion detection is sensitive enough
- Try increasing motion by shaking harder

### Compilation Errors

**Problem:** "esp_sleep.h not found"
- Install latest ESP32 board support (2.0.0 or later)
- Select correct board: "ESP32C6 Dev Module"

**Problem:** "U8g2lib.h not found" or similar
- Install missing libraries via Library Manager
- Verify library versions are compatible

**Problem:** Upload fails
- Check USB cable (must support data, not just charging)
- Hold BOOT button during upload if needed
- Select correct port in Tools menu
- Try lower upload speed (460800 or 115200)

## Customization

### Adjusting Timings

Edit these values in the respective files:

**Random Emotion Changes** (`EmotionScheduler.h`):
```cpp
_randomChangeInterval(15000)  // Change from 15000ms (15s) to desired value
```

**Blink Timing** (`mariunder_eyes.ino` in setup()):
```cpp
face->Blink.MinBlinkInterval = 2000;  // Minimum time between blinks (ms)
face->Blink.MaxBlinkInterval = 5000;  // Maximum time between blinks (ms)
face->Blink.DoubleBlinkChance = 20;   // % of blinks that are a double blink
```

**Look Timing** (`mariunder_eyes.ino` in setup()):
```cpp
face->Look.MinLookInterval = 1000;  // Minimum time before look change (ms)
face->Look.MaxLookInterval = 4000;  // Maximum time before look change (ms)
```

**Power Timeouts** (`PowerManager.h`):
```cpp
_sleepyTimeout(30000)      // Time until sleepy mode (ms)
_deepSleepTimeout(60000)   // Time until deep sleep (ms)
```

**MP3 / Volume Mode Timeout** (`EmotionScheduler.h`):
```cpp
_rotateModeTimeout(45000)   // Auto-exit after this long without rotation (ms)
```

**Eye Look & Feel** (`mariunder_eyes.ino` in setup()):
```cpp
face->Sparkle = true;                     // highlight dot in each eye
face->Inertia.Sensitivity = 2.5f;         // how strongly eyes swing on rotation
face->Inertia.TiltGain = 0.25f;           // tilt drift in px per degree (negative flips it, 0 = off)
face->Inertia.MaxTilt = 6.0f;             // max tilt drift (px)
face->NormalBrightness = 128;             // display contrast when awake
face->SleepyBrightness = 8;               // display contrast when drowsy
```

**Other tuning:**
- Emotion morph time: `transitionMs = 400` default of `changeEmotionTo()` in `EmotionScheduler.h`
- Gaze springiness: `Overshoot` in `EyeTransformation.h` (0 = no overshoot, 1.7 = ~10%)
- Hard-shake (dizzy) threshold: `HARD_SHAKE_G` in `EmotionScheduler.h` (default 1.3g spike; a normal shake is 0.8g)
- Pat / long press timing: `_patThreshold` / `_longPressThreshold` in `TouchSensorManager.h`
- MP3 / volume menus (`EmotionScheduler.h`): `TILT_STEP_DEG` (15°), `TILT_REARM_DEG` (7°), `TILT_FIRST_REPEAT_MS` / `TRACK_REPEAT_MS` / `VOLUME_REPEAT_MS` (hold-to-repeat), `PLAY_DELAY_MS` (countdown before a picked track plays)
- Mood effects: `adjustMood()` calls in `EmotionScheduler.h`; mood weights in `FaceBehavior.h`

### Modifying Emotions

Edit eye configurations in `EyePresets.h` (values are for the right eye; the left eye is mirrored):
- `Height`, `Width` for eye size/openness; `OffsetX`, `OffsetY` to shift the eye (+Y = up)
- `Slope_Top` for the lid angle: positive = inner corners down (angry), negative = inner corners up (sad/worried)
- `Radius_Top`, `Radius_Bottom` for corner rounding
- `Inverse_Radius_Bottom` to bite an arch out of the bottom (the "^ ^" happy eyes)

### Adding New Emotions

1. Add new emotion to `FaceEmotions.hpp` enum
2. Create preset in `EyePresets.h` `getPreset()` function
3. Add MP3 file to SD card folder 01/
4. Update emotion count and documentation

## Project Structure

```
mariunder_eyes/
├── mariunder_eyes.ino          # Main Arduino sketch
├── Common.h                    # Common definitions and pin config
├── FaceEmotions.hpp            # Emotion enum definitions
├── AsyncTimer.h/cpp            # Non-blocking timer utility
├── Animations.h                # Animation primitives (Ramp, Triangle, etc.)
├── EyeConfig.h                 # Eye parameter structure
├── EyePresets.h                # Predefined emotion configurations
├── Eye.h                       # Individual eye class
├── EyeDrawer.h                 # OLED rendering engine
├── MenuDrawer.h                # MP3 picker / volume screens and the tilt meter
├── BlinkAssistant.h            # Automatic blinking (random interval, double blinks)
├── LookAssistant.h             # Eye movement/gaze control and gaze sequences
├── InertiaAssistant.h          # Gyro-driven eye inertia
├── TouchSensorManager.h        # TTP223 tap / long press / very long press
├── FaceExpression.h            # Smooth emotion transitions
├── FaceBehavior.h              # Random behavior/emotion selection
├── Face.h                      # Main face controller
├── MotionManager.h             # MPU6050 integration
├── AudioManager.h              # MP3-TF-16P integration
├── PowerManager.h              # Power state management
├── EmotionScheduler.h          # Emotion scheduling and audio sync
└── README.md                   # This file
```

## Credits

This project is based on and adapted from:
- **esp32-eyes** GitHub project - Parametric eye animation system
- **U8g2** library by olikraus - Monochrome OLED graphics
- **I2Cdevlib MPU6050** and **Kalman Filter Library** - Motion sensor support
- **DFRobotDFPlayerMini** library - MP3 playback

## License

This project is provided as-is for educational and personal use.

## Contributing

Feel free to submit issues, suggestions, or improvements. This is an open-ended project with many possibilities for enhancement.

## Version History

- **v1.0** (2026-02-18): Initial implementation
  - 18 emotions with smooth transitions
  - Motion detection (shake, tap)
  - Audio synchronization
  - Power management with deep sleep
  - Wake-on-motion

## Future Enhancement Ideas

- BLE control for remote emotion triggering
- Microphone input for sound-reactive emotions
- Multiple emotion playlists (happy playlist, scary playlist, etc.)
- Battery voltage monitoring and low-power optimization
- NeoPixel LED integration for colored lighting effects
- Web interface for configuration
- Servo-controlled physical eyelids
- Multiple display support (both eyes on separate OLEDs)

---

**Enjoy your Mariunder Eyes project!** 👀
# mariunder-two
