# Insta360 BLE Remote for ESP32-S3

A Bluetooth Low Energy (BLE) remote control for Insta360 cameras (X3, X4, X5, etc.) built on ESP32-S3. Control your camera wirelessly with a simple button or serial commands.

## Features

- **Record/Shutter Button**: Start/stop recording or take photos in current camera mode
- **Hardware Button**: Physical button control (pin 12)
- **Serial Commands**: Full control via Serial Monitor
- **Auto-Connect**: Automatically scans and connects to your camera
- **Universal Stop**: Stop command works for any video mode

## Important Note

**The remote triggers actions in the camera's CURRENT mode** - it doesn't switch modes. Think of it as a wireless shutter/record button:
- Set camera to **Photo mode** → Press button/send `p` → Takes photo
- Set camera to **Video mode** → Press button/send `s` → Starts recording
- Set camera to **Bullet Time mode** → Press button/send `s` → Starts bullet time recording
- Set camera to **HDR mode** → Press button/send `s` → Starts HDR recording
- etc.

Change modes manually on the camera before using the remote.

## Hardware Requirements

- **ESP32-S3** development board (tested on ESP32-S3, not tested on other ESP32 variants)
- **Button/Switch**: Momentary button or switch connected between GPIO 12 and GND
- **Insta360 Camera**: X3, X5, or compatible camera with BLE support

## Wiring

```
ESP32-S3 Pin 12 ────[Button]──── GND
```

The button uses the ESP32's internal pull-up resistor, so only two connections are needed.

## Installation

1. Install the ESP32 board support in Arduino IDE:
   - Go to `File > Preferences`
   - Add this URL to "Additional Board Manager URLs":
     ```
     https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
     ```
   - Go to `Tools > Board > Boards Manager`
   - Search for "ESP32" and install "esp32 by Espressif Systems"

2. Select your board:
   - `Tools > Board > ESP32 Arduino > ESP32S3 Dev Module`

3. Install required libraries (usually included with ESP32 board support):
   - `BLEDevice.h`
   - `BLEUtils.h`
   - `BLEClient.h`

4. Upload the sketch to your ESP32-S3

## Usage

### Initial Setup

1. Power on your Insta360 camera
2. Power on/upload code to ESP32-S3
3. Open Serial Monitor at 115200 baud
4. The ESP32 will automatically scan for and connect to your camera
5. The device will automatically enter "app mode" to enable camera control
6. You should see: `=== Insta360 Remote Ready ===`

### Button Control

- **Press button** (grounds pin 12): Starts recording (in current camera mode)
- **Release button**: Stops recording (works in any mode)

The button acts as a wireless record button for whatever mode the camera is currently in.

### Serial Commands

Once connected, you can send commands via Serial Monitor:

| Command | Function |
|---------|----------|
| `s` or `S` | Start recording (in current video mode) |
| `t` or `T` | Stop recording (works in any mode) |
| `p` or `P` | Take photo (only works when camera is in photo mode) |
| `a` or `A` | Enter app mode (done automatically on connect) |
| `e` or `E` | Exit app mode |
| `r` or `R` | Reboot camera |

**Note:** The `s` command sends the "start recording" signal. The camera will record in whatever mode it's currently set to (normal video, bullet time, HDR, timeshift, loop, etc.).

## Technical Details

### BLE Service Information

- **Service UUID**: `0000be80-0000-1000-8000-00805f9b34fb`
- **Write Characteristic**: `0000be81-0000-1000-8000-00805f9b34fb`
- **Read Characteristic**: `0000be82-0000-1000-8000-00805f9b34fb`

### Command Protocol

Commands follow the Mode 0x04 protocol:
- Length byte (0x10 for 16-byte commands)
- Mode byte (0x04)
- Command byte (varies by function)
- Message counter (increments with each command)
- Footer bytes

Commands are automatically split into 20-byte chunks for BLE transmission.

## Troubleshooting

- **Camera not found**: Ensure camera is powered on and in range (within ~10 meters)
- **Connection fails**: Try power cycling both devices
- **Button not working**: Check wiring and ensure button connects pin 12 to GND. Set `buttonEnabled = true` in code if disabled for testing.
- **Photo command not working**: Make sure camera is in photo mode (not video mode)
- **Recording doesn't start**: Ensure camera is in a video mode (not photo mode)
- **Commands not executing**: Verify connection status in Serial Monitor

## Credits

This project uses command information and protocol details from:
- **[pchwalek/insta360_ble_esp32](https://github.com/pchwalek/insta360_ble_esp32)** - Original reverse engineering and command discovery

## License

This project is provided as-is for educational and personal use.

## Disclaimer

- Tested on **ESP32-S3** only - compatibility with other ESP32 variants is not guaranteed
- Use at your own risk - the authors are not responsible for any damage to your camera
