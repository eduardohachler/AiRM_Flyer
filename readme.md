# AiRM Flyer — Dual-Core Embedded Air Fryer Controller

**AiRM Flyer** is a modular, event-driven embedded firmware developed in C for the **Raspberry Pi Pico 2 W (RP2350)** using the official Pico SDK. Designed around a **dual-core (AMP) architecture**, non-blocking hardware polling, and a polymorphic state machine, the system controls preheating, convection cooking, defrosting, custom recipe scaling, safety door interlocks, and a 16x2 LCD interface.

---

## Key Engineering Highlights

* **Asymmetric Dual-Core Execution (`Core 0` + `Core 1`):**
  * **Core 0 (Real-Time Control & Logic):** Runs a 1 ms cooperative super-loop (`System_loop`) handling button debouncing, 20-sample ADC temperature filtering, door safety interlocks, thermal stage execution, PWM actuation, buzzer tone generation, and UI state logic. Includes a loop-overrun monitor (`> 10 ms` execution warning).
  * **Core 1 (Asynchronous Display Worker):** Dedicated exclusively to driving the 16x2 HD44780 LCD at 20 Hz (`display_process`), isolating blocking I2C transfers and datasheet `sleep_ms(2)` clear delays from Core 0's control loop.
* **Thread-Safe Display Pipeline (`pico/mutex.h`):** Core 0 writes formatted 16x2 frames and backlight power transitions into shadow buffers protected by `lcd_mutex` and dirty flags (`tela_dirty`, `power_dirty`). On power-up, Core 1 writes DDRAM contents *before* enabling the backlight to prevent visual garbage; on shutdown, it cuts the backlight *before* clearing.
* **Hardware & Simulation Portability:** Conditional compilation flags (`USE_CORE1` and `LCD_USE_I2C`) allow the exact same codebase to run on physical RP2350 hardware (dual-core + 100 kHz I2C backpack) or fall back to single-core execution with a 4-bit parallel GPIO LCD driver for **Wokwi** simulation.
* **Polymorphic Event-Driven State Machine:** Instead of monolithic `switch-case` blocks, each system state is defined as a declarative `StateEvents` struct (`Events.c`) binding hardware callbacks (`onOnOffBtn`, `onStartPauseBtn`, `onTempPlusBtn`, `onDoorOpen`, `drawScreen`, etc.) to modular handlers (`Actions.c`).

---

## Firmware Architecture

### Core & System Modules

| Module | Role & Technical Implementation |
| :--- | :--- |
| **`main.c`** | Entry point initializing debug UART/USB, system peripherals, and running the non-blocking `System_loop()`. |
| **`Core1.c`** | Launches `core1_entry()` via `multicore_launch_core1()` to execute the 20 Hz LCD refresh loop independently of Core 0. |
| **`System.c`** | Core orchestrator managing the super-loop and thermal process stages (`process_pre_aquecimento`, `process_ventilacao_cozimento`, `process_unfreeze`) via function pointers (`processLoop`), preserving microsecond-accurate remaining time across pauses and door openings. |
| **`Events.c`** | Declarative state-transition and callback-routing tables for all 7 system states (`STATE_OFF`, `STATE_MAIN_MENU`, `STATE_RECIPE_MENU`, `STATE_SET_QUANTITY`, `STATE_UNFREEZE_MENU`, `STATE_PREPARING`, `STATE_PAUSED`). |
| **`Actions.c`** | Implements state transition logic, parameter clamping (`MIN/MAX_TEMP`, `MIN/MAX_TIME`), door safety checks, and proportional mass-to-time/airflow scaling. |
| **`Recipes.c`** | Built-in preset table (`N_RECIPES = 7`: Frozen Fries, Chicken Drumsticks, Fish, Meat, Pizza, Vegetables, Cake) storing base mass (g), duration (s), mid-cycle flip requirement, target temperature (°C), and fan speed (%). |

### Hardware Abstraction & UI Modules

| Module | Role & Technical Implementation |
| :--- | :--- |
| **`Buttons.c`** | Scans 6 active-low buttons (`GP6`–`GP11`) every 5 ms with 25 ms (5-sample) debouncing, press/release edge detection, and dual-threshold long-press logic on `GP6` (**2 s** hold to power ON from `STATE_OFF`, **3 s** hold to power OFF when active, or short-press release for Start/Pause). |
| **`Sensor.c`** | Polls `ADC0` (`GP26`) and the door switch (`GP12`) every 5 ms. Applies a 20-sample block average (100 ms window to reject 50/60 Hz mains noise) mapped to `20 °C–220 °C`, and 50 ms (10-sample) debouncing for `onDoorOpen` / `onDoorClose` events. |
| **`Display.c`** | Dual-mode HD44780 driver (100 kHz `I2C0` or 4-bit parallel GPIO) featuring mutex-synchronized double buffering and custom CGRAM glyphs (`ç` and `ã`) for localized UI messages. |
| **`Screen.c`** | View layer rendering each state screen, timed overlay notifications (`showMessage`), and stateful non-blocking marquee text scrolling (`get_scroll_window`, 1 s edge pause, 200 ms step) for strings exceeding 16 characters. |
| **`PWM.c` & `Buzzer.c`** | Hardware PWM generation at **125 Hz (8 ms period)** for fan (`GP16`) and heater (`GP18`) power control, plus non-blocking acoustic feedback (`GP13`) for key clicks, input limits, mid-cycle food-flip reminders, and cycle completion. |

---

## Thermal Control & Cooking Flow

1. **Preheating (`PRE_AQUECIMENTO`):** Engages the heater proportionally (`(target_temp - 20) * 100 / 200`) with the fan off (`0%`) for a minimum of 20 s until the chamber enters `TEMP_DEAD_ZONE`.
2. **Convection Cooking (`VENTILACAO_COZIMENTO`):** Activates the fan at the configured duty cycle and counts down `remaining_time`. If temperature drifts outside `TEMP_DEAD_ZONE` or the door is opened, remaining time is saved and the controller automatically re-enters preheating once closed.
3. **Mid-Cycle Flip Alert:** For recipes flagged with `flip_halfway = true`, the system pauses at 50% remaining time, sounds an alert chime, and prompts `"Vire o alimento."` on the LCD until the user resumes.
4. **Recipe Mass Scaling (`STATE_SET_QUANTITY`):** Users can increase food weight in `+100 g` steps (up to `+1000 g` above base mass), automatically adding `+1 min` of cooking time and `+5%` fan speed (capped at 100%) per step.
5. **Defrost Mode (`DESCONGELANDO`):** Operates at `50 °C` and `40%` fan speed in 2-minute intervals, prompting `"Continuar descongelamento?"` at the end of each cycle.

---

## Hardware Pinout (RP2350 / Raspberry Pi Pico 2 W)

| Function | GPIO | Peripheral / Mode | Notes |
| :--- | :---: | :---: | :--- |
| **LCD 16x2 (SDA)** | `GP4` | `I2C0 SDA` | I2C backpack mode (`LCD_USE_I2C`) |
| **LCD 16x2 (SCL)** | `GP5` | `I2C0 SCL` | 100 kHz I2C clock |
| **Button 1: Power / Start-Pause** | `GP6` | `GPIO_IN` (Pull-up) | 2 s hold ON, 3 s hold OFF, tap Start/Pause |
| **Button 2: Temp (+)** | `GP7` | `GPIO_IN` (Pull-up) | `+5 °C` / Previous recipe |
| **Button 3: Temp (-)** | `GP8` | `GPIO_IN` (Pull-up) | `-5 °C` / Next recipe |
| **Button 4: Time (+)** | `GP9` | `GPIO_IN` (Pull-up) | `+30 s` / `+100 g` mass |
| **Button 5: Time (-)** | `GP10` | `GPIO_IN` (Pull-up) | `-30 s` / `-100 g` mass |
| **Button 6: Recipes / Back** | `GP11` | `GPIO_IN` (Pull-up) | Opens Recipes / Unfreeze / Abort |
| **Door Sensor** | `GP12` | `GPIO_IN` (Pull-up) | 50 ms debounced safety interlock |
| **Buzzer** | `GP13` | `PWM` | Non-blocking UI & alert tones |
| **Status / Alert LED** | `GP14` | `GPIO_OUT` | Current-limiting resistor required |
| **Heater / Door Indicator LED** | `GP15` | `GPIO_OUT` | Visual state feedback |
| **Fan PWM** | `GP16` | `PWM0 A` | 8 ms period (125 Hz) |
| **Heater PWM** | `GP18` | `PWM1 A` | 8 ms period (125 Hz) |
| **Temperature Sensor** | `GP26` | `ADC0` | Analog input (`20 °C–220 °C` range, 20x averaged) |

---

## Hardware Setup & Prototype

<!-- Optional: add your benchtop or Wokwi simulation image inside assets/ and uncomment below -->

<p align="center">
  <img src="assets/Air_Flyer_prototype.jpg" alt="AiRM Flyer RP2350 prototype" width="500"/>
  <br>
  <em>Benchtop prototype running on a Raspberry Pi Pico 2 W (RP2350) with I2C 16x2 LCD, tactile controls, and PWM outputs.</em>
</p>


---

## Authors & Context

Developed as a university embedded systems project for **Microprocessors** at **UFRGS** (Federal University of Rio Grande do Sul).
* **Authors:** Eduardo Lenhard Hachler & Luiz Gustavo Travessas de Bem *(https://github.com/alifepretend)*
