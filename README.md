# PREDICTIVE MICROCLIMATE & PHOTOTROPIC PLANT TRAY FOR PECHAY (*Brassica rapa* subsp. *chinensis*) SPROUTS USING EMBEDDED DSP

## Overview

The project is an automated plant-care and microclimate-regulation system designed to support seedling germination—specifically pechay—by dynamically managing both light exposure and thermal conditions over time. Rather than leaving seedlings exposed to uneven illumination or sudden heat buildup during daylight hours, the system continuously senses ambient light balance across left and right directions and monitors air temperature trends to decide when to orient the tray toward usable light, return it to a neutral position, or deploy shading protection. This dual focus allows the tray to maximize beneficial light when conditions are favorable while stepping in early when warming trends threaten to push the microclimate past comfortable limits.

At the core of its operation is a balance between responsiveness and stability in a real-world physical environment. Light levels shift as clouds pass, shadows move, or surrounding light sources vary, while temperatures drift gradually or fluctuate with airflow and sensor noise. By pairing directional light-seeking behavior with trend-aware thermal shading and smooth mechanical motion, the system avoids jerky movements, rapid back-and-forth switching around decision boundaries, and abrupt mechanical shifts that could disturb delicate seedlings or strain the moving mechanism.

Conceptually, the project approaches environmental regulation as a signal-driven process where raw sensor observations are interpreted over time and translated into controlled physical adjustments. Directional optical comparison guides how the tray tracks brighter light or settles when illumination is balanced or dim, while historical temperature progression informs a forward-looking comfort check that triggers shading before overheating becomes sustained. Together, these behaviors turn passive plant support into a responsive, self-regulating germination environment.

## Digital Signal Processing Logic

### Cross-Correlation (R<sub>xy</sub>) as the Dual-Channel Light-Tracking Model

In the proposed signal-processing architecture, cross-correlation between the Left and Right optical channels models spatial-temporal alignment and directional lead/lag relationships across light variations rather than treating each sensor in isolation. In the real-time execution loop, multi-lag correlation sums are streamlined into direct differential comparison (`valL - valR`) to preserve fast, deterministic loop timing while keeping R<sub>xy</sub> as the theoretical dual-sensor relationship model.

### Time-Shifted Backward Finite Difference & Persistence Filtering

Temperature samples are buffered and evaluated across a discrete sample shift (`SHIFT_K = 3`) to estimate the rate of temperature change (°C/min) and extrapolate a 30-minute forecast (`projectedTempC`), paired with a consecutive-sample streak requirement (`CONSECUTIVE_COUNT_REQ = 5`) around `COMFORT_TEMP_C = 32.0°C` to filter out isolated thermal fluctuations before toggling shade state.

## Materials

The hardware build centers on an **Arduino Nano** acting as the main controller for both optical tracking and microclimate shading on a 3×2 plant tray.

| Component | Qty | Use |
|-----------|:---:|-----|
| **Arduino Nano** | 1 | Main controller running the 150 ms detection and non-blocking servo loop |
| **MG996R Servo** | 1 | Tray / light-seeker actuator on pin `D9` |
| **SG90 Servo** | 1 | Shade actuator on pin `D11` |
| **DHT22 Sensor** | 1 | Temperature/humidity sensor on pin `D2` |
| **LDRs (Photoresistors)** | 2 | Left and right optical sensors feeding analog pins `A0` and `A1` |
| **10 kΩ Resistors** | 3 | Two for LDR voltage dividers (`A0`, `A1`) and one pull-up on DHT22 data/VCC |
| **10,000 µF Electrolytic Capacitor** | 1 | Bulk decoupling / smoothing capacitor across the 6V supply rail |
| **LM2596 DC-DC Step-Down Buck Converter** | 1 | Steps down supply input to regulated 5V (OUT+ / OUT−) for logic and sensors |
| **LCD I2C 16×2** | 1 | Status display on I2C bus (SDA on `A4`, SCL on `A5`) |
| **Plant 3×2 Tray** | 1 | Seedling tray for pechay germination |
| **UV Greenhouse Cover Plastic & Popsicle Sticks** | — | Shading cover and mechanical linkage / framing |

---
