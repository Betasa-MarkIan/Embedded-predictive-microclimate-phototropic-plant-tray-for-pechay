PREDICTIVE MICROCLIMATE & PHOTOTROPIC PLANT TRAY FOR PECHAY (BRASSICA RAPA SUBSP. CHINENSIS) SPROUTS USING EMBEDDED DSP

I. INTRODUCTION
The project is an automated plant-care and microclimate-regulation system designed to support seedling germination—specifically pechay—by dynamically managing both light exposure and thermal conditions over time. Rather than leaving seedlings exposed to uneven illumination or sudden heat buildup during daylight hours, the system continuously senses ambient light balance across left and right directions and monitors air temperature trends to decide when to orient the tray toward usable light, return it to a neutral position, or deploy shading protection. This dual focus allows the tray to maximize beneficial light when conditions are favorable while stepping in early when warming trends threaten to push the microclimate past comfortable limits.
At the core of its operation is a balance between responsiveness and stability in a real-world physical environment. Light levels shift as clouds pass, shadows move, or surrounding light sources vary, while temperatures drift gradually or fluctuate with airflow and sensor noise. By pairing directional light-seeking behavior with trend-aware thermal shading and smooth mechanical motion, the system avoids jerky movements, rapid back-and-forth switching around decision boundaries, and abrupt mechanical shifts that could disturb delicate seedlings or strain the moving mechanism.
Conceptually, the project approaches environmental regulation as a signal-driven process where raw sensor observations are interpreted over time and translated into controlled physical adjustments. Directional optical comparison guides how the tray tracks brighter light or settles when illumination is balanced or dim, while historical temperature progression informs a forward-looking comfort check that triggers shading before overheating becomes sustained. Together, these behaviors turn passive plant support into a responsive, self-regulating germination environment.

II. DIGITAL SIGNAL PROCESSING USED

Cross-Correlation (Rxy) as the Dual-Channel Light-Tracking Model: In the proposed signal-processing architecture, cross-correlation between the Left and Right optical channels models spatial-temporal alignment and directional lead/lag relationships across light variations rather than treating each sensor in isolation. In the real-time execution loop, multi-lag correlation sums are streamlined into direct differential comparison (valL - valR) to preserve fast, deterministic loop timing while keeping Rxy as the theoretical dual-sensor relationship model. 

Time-Shifted Backward Finite Difference & Persistence Filtering: Temperature samples are buffered and evaluated across a discrete sample shift (SHIFT_K = 3) to estimate the rate of temperature change (°C/min) and extrapolate a 30-minute forecast (projectedTempC), paired with a consecutive-sample streak requirement (CONSECUTIVE_COUNT_REQ = 5) around COMFORT_TEMP_C = 32.0°C to filter out isolated thermal fluctuations before toggling shade state. 

III. MATERIALS
The hardware build centers on an Arduino Nano acting as the main controller for both optical tracking and microclimate shading on a 3×2 plant tray. Light sensing comes from two LDRs paired with 10kΩ resistors as voltage dividers into analog pins A0 and A1, while temperature monitoring uses a DHT22 sensor on digital pin D2 with a 10kΩ pull-up resistor between its data and power lines. Actuation is split between an MG996R servo on D9 for tray positioning and an SG90 servo on D11 for moving the shade assembly.
To support the mechanical frame and growing environment, the setup uses popsicle sticks and UV greenhouse cover plastic alongside the 3×2 plant tray and a 16×2 I2C LCD wired to A4 (SDA) and A5 (SCL). Power is split so the servos draw directly from the 6V supply—stabilized by a 10,000 µF electrolytic capacitor across the supply rail—while an LM2596 DC-DC step-down buck converter regulates power down to 5V for the Arduino Nano, LCD, DHT22, and LDR voltage dividers.

Component
Qty
Use
Arduino Nano
1
Main controller running the 150 ms detection and non-blocking servo loop 
MG996R Servo
1
Tray / light-seeker actuator on pin D9 
SG90 Servo
1
Shade actuator on pin D11 
DHT22 Sensor
1
Temperature/humidity sensor on pin D2 
LDRs (Photoresistors) 
2
Left and right optical sensors feeding analog pins A0 and A1 
10kΩ Resistors 
3
Two for LDR voltage dividers (A0, A1) and one pull-up on DHT22 data/VCC 
10,000 µF Electrolytic Capacitor 
1
Bulk decoupling / smoothing capacitor across the 6V supply rail 
LM2596 DC-DC Step-Down Buck Converter 
1
Steps down supply input to regulated 5V (OUT+ / OUT-) for logic and sensors 
LCD I2C 16×2 
1
Status display on I2C bus (SDA on A4, SCL on A5) 
Plant 3×2 Tray 
1
Seedling tray for pechay germination 
UV Greenhouse Cover Plastic & Popsicle Sticks 
_
Shading cover and mechanical linkage / framing 


IV. CIRCUIT DESCRIPTION

On the high-current side, the 6V positive (+ / red) rail feeds the MG996R red wire, SG90 red wire, LM2596 IN+, and the longer leg (anode) of the 10,000 µF electrolytic capacitor. All return lines share a common ground tied to the 6V negative (- / black) rail: MG996R black, SG90 black, the shorter leg (cathode) of the 10,000 µF capacitor, Arduino Nano GND, LM2596 IN-, LM2596 OUT-, LCD GND, DHT22 GND, and the ground side of both LDR + 10kΩ voltage dividers.
From the regulated side of the power stage, LM2596 OUT+ supplies 5V to Arduino Nano 5V, LCD VCC, DHT22 +, and the supply side of both LDR + 10kΩ dividers. On the Arduino Nano signal pins, D2 reads the DHT22 output (bridged to + by a 10kΩ resistor), D9 drives the MG996R signal line, D11 drives the SG90 signal line, A0 and A1 read the Left and Right LDR voltage-divider midpoints, and A4 (SDA) and A5 (SCL) communicate with the I2C LCD.
1. Power Rails
6V Supply (+ / Red): Connects to MG996R red, SG90 red, LM2596 IN+, and the longer leg (anode) of the 10,000 µF capacitor.
6V Supply (- / Black / Common Ground): Connects to MG996R black, SG90 black, 10,000 µF capacitor shorter leg (cathode), Arduino Nano GND, LM2596 IN-, LM2596 OUT-, LCD GND, DHT22 GND, and the ground side of both LDR + 10kΩ voltage dividers.
LM2596 OUT+ (Regulated 5V): Connects to Arduino Nano 5V, LCD VCC, DHT22 +, and the high side of both LDR + 10kΩ voltage dividers.
2. Arduino Nano I/O Mapping
D2: DHT22 data (OUT), with a 10kΩ pull-up resistor connected between DHT22 OUT and +.
D9: MG996R signal wire.
D11: SG90 signal wire.
A0 & A1: Midpoints of the two LDR / 10kΩ voltage dividers (Left and Right optical channels).
A4 (SDA) & A5 (SCL): LCD I2C data and clock lines.

V. SCHEMATIC
