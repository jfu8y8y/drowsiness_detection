# Driver Drowsiness Detection (ESP32-S3 CAM)

Offline driver drowsiness detection prototype built on the **ESP32-S3 CAM (OV2640)** using an **Edge Impulse** object detection model (`EI_CLASSIFIER_OBJECT_DETECTION`). When drowsiness is detected repeatedly, the system triggers a buzzer and red LED and stops the DC motor.

## Repository Structure

- `drowsiness_detection.ino` — Main Arduino sketch
- `lib/ei-w.g2z-project-1-arduino-1.0.3-impulse-#1.zip` — Exported Edge Impulse Arduino library (`w.g2z-project-1_inferencing.h`, `5.02 MB`)

## Hardware Requirements

- ESP32-S3 CAM board with **OPI PSRAM** and `OV2640` camera
- Buzzer
- Red LED & Green LED (with current-limiting resistors)
- DC motor + motor driver supporting `ENA`, `IN1`, and `IN2` pins

## Pinout

### Camera — ESP32-S3 CAM (OV2640)

| Signal | GPIO |
| :--- | :---: |
| `PWDN_GPIO_NUM` | `-1` |
| `RESET_GPIO_NUM` | `-1` |
| `XCLK_GPIO_NUM` | `15` |
| `SIOD_GPIO_NUM` | `4` |
| `SIOC_GPIO_NUM` | `5` |
| `Y9_GPIO_NUM` | `16` |
| `Y8_GPIO_NUM` | `17` |
| `Y7_GPIO_NUM` | `18` |
| `Y6_GPIO_NUM` | `12` |
| `Y5_GPIO_NUM` | `10` |
| `Y4_GPIO_NUM` | `8` |
| `Y3_GPIO_NUM` | `9` |
| `Y2_GPIO_NUM` | `11` |
| `VSYNC_GPIO_NUM` | `6` |
| `HREF_GPIO_NUM` | `7` |
| `PCLK_GPIO_NUM` | `13` |

### Alerts & Motor Control

| Macro | Component | GPIO |
| :--- | :--- | :---: |
| `BUZZER_PIN` | Buzzer | `1` |
| `LED_RED_PIN` | Red LED | `42` |
| `LED_GREEN_PIN` | Green LED | `2` |
| `MOTOR_ENA` | Motor Driver Enable (`ENA`) | `14` |
| `MOTOR_IN1` | Motor Driver Input 1 (`IN1`) | `21` |
| `MOTOR_IN2` | Motor Driver Input 2 (`IN2`) | `47` |

## Camera Configuration

- `xclk_freq_hz`: `20000000` (20 MHz)
- `pixel_format`: `PIXFORMAT_RGB565`
- `frame_size`: `FRAMESIZE_96X96`
- `fb_count`: `1`
- `fb_location`: `CAMERA_FB_IN_PSRAM`
- `grab_mode`: `CAMERA_GRAB_LATEST`

## How It Works

1. **Image Capture & Conversion:** Captures frames via `esp_camera_fb_get()`, converts them from `PIXFORMAT_RGB565` to `RGB888` via `fmt2rgb888()` into `snapshot_buf` (allocated in PSRAM via `ps_malloc`), and returns the frame buffer.
2. **Object Detection:** Runs the Edge Impulse classifier (`run_classifier`) and scans bounding boxes for `"drowsy"` and `"awake"`, storing the highest confidence score for each (`maxDrowsy`, `maxAwake`).
3. **Counter & Hysteresis Logic (`drowsyCount`, `0`–`4`):**
   - If `maxDrowsy >= DROWSY_THRESHOLD` (`0.60f`), `drowsyCount` increments (max `4`).
   - Otherwise, `drowsyCount` decrements (min `0`). *(Note: `AWAKE_THRESHOLD = 0.60f` is defined but currently unused in the decrement condition.)*
   - When `drowsyCount >= 3` → calls `setCarState(true)` (**Alert / Stop**).
   - When `drowsyCount == 0` → calls `setCarState(false)` (**Normal / Run**).

### Output States (`setCarState`)

| State | Buzzer | Red LED | Green LED | Motor (`IN1` / `IN2` / `ENA`) |
| :--- | :---: | :---: | :---: | :---: |
| **Alert / Stop (`true`)** | `HIGH` | `HIGH` | `LOW` | `LOW` / `LOW` / `LOW` |
| **Normal / Run (`false`)** | `LOW` | `LOW` | `HIGH` | `HIGH` / `LOW` / `HIGH` |

> Motor control uses digital `HIGH`/`LOW` on `MOTOR_ENA` (on/off, without PWM speed control). On boot, `setup()` sets the system to the normal/run state via `setCarState(false)`.

## Setup & Upload

1. Open **Arduino IDE** (tested on version `2.3.11`).
2. Select the board: **ESP32S3 Dev Module**.
3. Under **Tools**, set **PSRAM** to **OPI PSRAM** (required by both the camera framebuffer and `snapshot_buf`).
4. Install the bundled Edge Impulse library:
   - Go to **Sketch → Include Library → Add .ZIP Library...**
   - Select `lib/ei-w.g2z-project-1-arduino-1.0.3-impulse-#1.zip`.
5. Open `drowsiness_detection.ino` (keeping it inside a folder named `drowsiness_detection`).
6. Upload the sketch to the **ESP32-S3 CAM** and open the Serial Monitor at **`115200`** baud.

## Serial Monitor & Troubleshooting

- **Baud Rate:** `115200`
- **Startup Success:** Prints `Ready.`
- **Runtime Output:**
  ```text
  Awake: 0.00 | Drowsy: 0.00 | Count: 0/4
  ```
- **Common Errors:**
  - `Camera Init Failed!` — Verify camera ribbon connection and OV2640 pin mapping.
  - `PSRAM Error! Enable OPI PSRAM in Tools.` — Enable **OPI PSRAM** under **Tools → PSRAM** and re-upload.
