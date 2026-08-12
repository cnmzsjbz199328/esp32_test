# BLE Shared Foundation and Board-by-Board Delivery Plan (v2.0)

Date: 2026-08-11
Status: Pivot Approved - Pure Input Controller Architecture

## 0. Architectural Principles & Device Role Boundary

### 0.1 Core Role Boundary

To prevent responsibility creep and feature clutter, the ecosystem strict boundaries are defined as follows:

| Role | Responsibilities | Forbidden Responsibilities |
|---|---|---|
| **Cardputer (Controller)** | BLE device scanning, selection/pairing, connection status, keyboard/text/IMU event forwarding, explicit disconnect. | Remote WiFi credential editing, volume/brightness sliders, remote message/alert dialogs, remote shutdown/reboot buttons, lower-device app menus. |
| **Lower Devices (下位机)** | Own UI rendering (Home, Local Settings, Apps), page routing/navigation, focus management, text input session handling, local audio/brightness feedback. | Assuming input originates strictly from Cardputer (must remain 100% operable via standard Bluetooth keyboard or onboard touch/buttons). |
| **BLE Protocol** | Universal, standardized input event stream (`input.key`, `input.text`, `input.imu`) & capability declarations (`sys.info`). | Defining or rendering remote business UIs on the controller. |

### 0.2 Standard Input Equivalence Principle

If Cardputer is replaced by any standard off-the-shelf Bluetooth keyboard, the lower device's UI, settings, and apps MUST remain fully functional. Cardputer is merely one specific physical input hardware source transmitting standard input contract events.

---

## 1. Multi-Phase Implementation Strategy

### Phase 0: Boundary Freeze & HTML UI Review Bench (`demo.html`)
- Freeze current firmware baseline as rollback safety net.
- Transform `demo.html` into a **Multi-Device UI Review Bench** containing interactive prototypes for all target screens (`amoled_206`, `cardputer`, `touch_lcd_154`, `lcd_085`, `epaper_154`, `geek`).
- Deliver browser-based interactive prototype for review prior to writing hardware firmware code.

### Phase 1: Flagship UI Benchmark - `amoled_206`
- Use `amoled_206` (240x296 portrait) as the visual and interaction benchmark.
- Implement full local UI: Device Homepage/App launcher, Local Settings (WiFi, Brightness, Volume, System Info), and Keypad-navigable Demo App.
- Support both onboard touch and remote keyboard navigation (`↑`, `↓`, `←`, `→`, `Enter`, `Esc/Back`).

### Phase 2: Cardputer Minimalism Refactoring
- Converge Cardputer UI to **2 layers only**:
  1. `Device Scanner & Selector`
  2. `Connected Input Pass-Through Mode` (Displays connected target device name, active input channel [KEY / TEXT / IMU], and connection status).
- Remove Settings tab, WiFi credential form, volume/brightness sliders, remote `ui.message` triggers, and system power commands.
- Convert IMU to a pure conditional input stream activated only when lower device requests tilt input.

### Phase 3: Compact LCD Navigation - `lcd_085`
- Implement high-density paged list UI for 128x128 screen.
- Verify full keyboard navigation and text entry session on small display without desktop-style menu clutter.

### Phase 4: Low-Refresh Model - `epaper_154`
- Implement discrete page-flip UI (200x200 EPD).
- Enforce refresh coalescing and quiet intervals; avoid continuous dynamic animations.

### Phase 5: Additional Boards Convergence - `touch_lcd_154` & `geek`
- Port `touch_lcd_154` (240x240 touch-first homepage with keyboard fallback).
- Port `geek` (128x64 mono OLED static info display with minimal paged navigation).

---

## 2. Universal Input Contract (v0.4 Wire Protocol)

### 2.1 Capability Reporting (`sys.info`)
Lower devices report supported input capabilities in `sys.info.caps`:
- `input.remote.key`: Accepts semantic key events.
- `input.remote.text`: Accepts text field session entry.
- `input.remote.imu`: Accepts motion-control samples (tilt/accel).

Cardputer reads capabilities to enable relevant input channels, but NEVER constructs remote configuration forms based on them.

### 2.2 Input Wire Messages

#### Key Event (`input.key`)
```json
{"v":1,"rid":101,"op":"input.key","key":"enter","event":"press"}
```
- Standard keys: `up`, `down`, `left`, `right`, `enter`, `back`, `space`, `char`.
- Events: `down`, `up`, `repeat`, `press`.
- No raw Cardputer scan codes.

#### Text Session (`input.text`)
Transmitted ONLY when lower device explicitly initiates a text input session (e.g., lower device prompts for WiFi password or label):
```json
{"v":1,"rid":102,"op":"input.text","session":"wifi.psk","text":"MySecretPass","final":true}
```

#### IMU Motion Event (`input.imu`)
Transmitted ONLY when lower device enters a motion-control scene:
```json
{"v":1,"rid":103,"op":"input.imu","seq":88,"ax":150,"ay":-320,"az":980,"gx":0,"gy":5,"gz":-2}
```

---

## 3. Acceptance Criteria

1. **Cardputer Cleanliness**: Cardputer UI contains zero lower-device setting controls (no WiFi, volume, brightness, or test message triggers).
2. **Input Equivalence**: Any standard Bluetooth keyboard connected to a lower device achieves 100% identical menu navigation and app interaction as Cardputer.
3. **UI State Machine Consistency**: Lower device touch actions and external keyboard keypresses update the same underlying UI state machine seamlessly.
4. **Triple Alignment**: `demo.html`, BLE Protocol spec, and C++ firmware UI share identical page naming, key mappings, and input session behavior.
5. **HTML Prototype Pre-Approval**: No firmware code modification is started without explicit review and approval of the HTML prototype.

