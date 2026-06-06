#include <Arduino.h>
#include <EEPROM.h>
#include "Button.h"

/**
 * Ebike PAS-to-Throttle Converter (PlatformIO Version)
 * Board: Arduino Nano R4
 * Features: 
 * - EMA Smoothing (Memory Efficient)
 * - Multiple Assist Levels with Button Control
 * - True Analog via DAC on Pin A0 (12-bit Resolution)
 * - Calibration Mode with EEPROM Storage
 * - Serial Plotter Telemetry
 * - Walk Mode (Hold OK button)
 */

// --- Pin Definitions ---
const int PAS_PIN    = 2; // D2
const int DAC_OUT    = A0; // DAC
const int BTN_UP     = 4; // D4
const int BTN_DOWN   = 3; // D3
const int BTN_OK     = 5; // D5

// --- Configurable Constants ---
const int NUM_MAGNETS           = 14; 
const int START_PULSES          = 2;
const unsigned long TIMEOUT_MS  = 220;
const unsigned long LOOP_PERIOD_MS = 2; // 500Hz loop rate
const float MIN_RPM             = 20.0f;
const float MAX_RPM             = 90.0f;
const int MAX_DAC_VAL           = 3000; 
const int IDLE_DAC              = 800;

// Walk Mode Settings
const int WALK_DAC_OFFSET       = 600;   
// const float DAC_RAMP_SPEED      = 50.0f; 

int minDAC                      = 900; 
int assistLevel                 = 0;
bool isCalibrating              = false;
bool isWalking                  = false;
const float powerScales[]       = {0.0f, 0.25f, 0.35f, 0.45f, 0.60f, 0.80f, 1.0f};
const float MIN_ASSIST_FACTOR   = 0.9f;

// --- EMA Smoothing Settings (Asymmetric) ---
// Higher = Faster response, Lower = Smoother.
const float EMA_ALPHA_ATTACK = 0.008f; // Fast response when pedaling speeds up
const float EMA_ALPHA_DECAY  = 0.007f; // Slower glide when pedaling stops

volatile unsigned long lastPulseTime = 0;
volatile unsigned long latestInterval = 0;
volatile int pulseCount = 0;

float currentRPM = 0.0f;
float smoothedRPM = 0.0f;
// float currentDAC = IDLE_DAC; 

Button btn_up(BTN_UP, true, false);
Button btn_down(BTN_DOWN, true, false);
Button btn_ok(BTN_OK, true, false);

// --- Function Prototypes ---
void onPulse();
void onPressUp();
void onPressDown();
void onHoldOK();
void onHoldReleaseOK();
void checkCalCombo();
void updateLED(int currentVal);
void writeRGB(int r, int g, int b);

void setup() 
{
    analogWriteResolution(12); 
    analogWrite(DAC_OUT, IDLE_DAC);
    
    // External pullups/protection board active -> INPUT mode
    pinMode(PAS_PIN, INPUT); 
    
    pinMode(LEDR, OUTPUT); 
    pinMode(LEDG, OUTPUT); 
    pinMode(LEDB, OUTPUT);

    writeRGB(4095, 4095, 4095);

    btn_up.attachPressed(onPressUp);
    btn_down.attachPressed(onPressDown);
    btn_ok.attachLongPressHeld(onHoldOK);
    btn_ok.attachLongPressStop(onHoldReleaseOK);

    Serial.begin(115200);

    uint16_t savedDAC;
    EEPROM.get(0, savedDAC);
    if (savedDAC >= 100 && savedDAC <= 2000)
    {
        minDAC = savedDAC;
    }

    writeRGB(4095, 4095, 4095); // All OFF (Common Anode 12-bit)
    attachInterrupt(digitalPinToInterrupt(PAS_PIN), onPulse, FALLING);

    Serial.println("--- System Initialized (EMA Filter) ---");
    Serial.print("Loaded minDAC: "); Serial.println(minDAC);
    Serial.println("Hold UP+DOWN for 2s to enter Calibration Mode.");
}

void loop()
{
    btn_up.update();
    btn_down.update();
    btn_ok.update();
    checkCalCombo();
    
    static unsigned long lastLoopTime = 0;
    static unsigned long lastPlotTime = 0;
    static int throttleOutput;
    float targetDAC, rpmScalar, floorDAC;

    unsigned long now = millis();

    if (isCalibrating)
    {
        analogWrite(DAC_OUT, minDAC);
        writeRGB(0, 0, 0); // White
        return; 
    }

    // 1. Sampling Loop - Handles Sampling AND Output Ramping
    if (now - lastLoopTime >= LOOP_PERIOD_MS)
    {
        lastLoopTime = now;
        
        // --- RPM Calculation ---
        if (now - lastPulseTime > TIMEOUT_MS)
        {
            currentRPM = 0.0f;
            pulseCount = 0;
        }
        else
        {
            if (latestInterval > 0)
            {
                currentRPM = 60000.0f / (float)(latestInterval * NUM_MAGNETS);
            }
        }
        
        // --- EMA Math (Asymmetric) ---
        // Use faster alpha for acceleration, slower alpha for deceleration/stopping
        float currentAlpha = (currentRPM >= smoothedRPM) ? EMA_ALPHA_ATTACK : EMA_ALPHA_DECAY;
        smoothedRPM = (currentAlpha * currentRPM) + ((1.0f - currentAlpha) * smoothedRPM);

        // --- Target Calculation ---
        // Default to "Idle" DAC output, calculate whether actual target if not idling
        targetDAC = IDLE_DAC;

        if (isWalking)
        {
            // Walk Mode Override (Independent of Assist Level)
            targetDAC = (float)(minDAC + WALK_DAC_OFFSET);
        }
        else if (pulseCount >= START_PULSES || throttleOutput > IDLE_DAC)
        {
            if (assistLevel > 0)
            {
                if (smoothedRPM >= MIN_RPM)
                {
                    // Convert RPM to 0-1 scalar based on RPM range
                    rpmScalar = (smoothedRPM - MIN_RPM) / (MAX_RPM - MIN_RPM);
                    rpmScalar = constrain(rpmScalar, 0.0f, 1.0f);
                    
                    // Floor the RPM scalar so it bounds between MIN_ASSIST_FACTOR and 1.0f
                    rpmScalar = MIN_ASSIST_FACTOR + ((1.0f - MIN_ASSIST_FACTOR) * rpmScalar);

                    targetDAC = (float)minDAC + (powerScales[assistLevel] * rpmScalar * (float)(MAX_DAC_VAL - minDAC));
                }
                else if (smoothedRPM > 18.0f)
                {
                    // Smoothly decay from the minimum assist cliff down to IDLE_DAC
                    floorDAC = (float)minDAC + (powerScales[assistLevel] * MIN_ASSIST_FACTOR * (float)(MAX_DAC_VAL - minDAC));
                    
                    // Linear interpolation from IDLE_DAC (at 0 RPM) to floorDAC (at MIN_RPM)
                    targetDAC = IDLE_DAC + ((smoothedRPM / MIN_RPM) * (floorDAC - IDLE_DAC));
                }
            }
        }

        // Safety Clamp
        throttleOutput = constrain((int)targetDAC, IDLE_DAC, MAX_DAC_VAL);
        
        analogWrite(DAC_OUT, throttleOutput);
        updateLED(throttleOutput);
    }

    // 2. Telemetry Stream (Plotter Ready)
    if (now - lastPlotTime > 50)
    {
        int plotOutput = (int)throttleOutput; 
        
        Serial.print("Raw_RPM:");      Serial.print(currentRPM, 1);   Serial.print(",");
        Serial.print("Smoothed_RPM:"); Serial.print(smoothedRPM, 1);  Serial.print(",");
        Serial.print("DAC_Val:");      Serial.print(plotOutput);      Serial.print(",");
        
        // Add status flag to graph (offset for visibility)
        int statusVal = (isWalking) ? 500 : (assistLevel * 1000);
        Serial.print("Mode:");         Serial.print(statusVal); 
        Serial.println();
        lastPlotTime = now;
    }
}

void checkCalCombo()
{
    // -------------------------------------------------
    // 1. Enter Calibration: Hold UP + DOWN for 2s
    // -------------------------------------------------
    if (btn_up.isLongPressed() && btn_down.isLongPressed())
    {        
        // Only trigger if we aren't already calibrating
        if (!isCalibrating && min(btn_up.getHoldTime(), btn_down.getHoldTime()) > 2000)
        {
            isCalibrating = true;
            Serial.println("\n>>> CALIBRATION MODE ACTIVE (Hold OK to Save) <<<");
        }
    }
}

void updateLED(int currentVal)
{
    // Map DAC output (0-3350) to LED Brightness (0-4095)
    // Common Anode: 4095 = OFF, 0 = Bright
    int breathe;
    int bright = map(currentVal, 0, MAX_DAC_VAL, 3500, 0); 
    
    if (isWalking)
    {
        // Walk Mode: White
        writeRGB((bright / 2), (bright / 2), (bright / 2));
    }
    else
    {
        switch (assistLevel)
        {
        case 0:
            // Standby Breathing (White)
            // Cosine oscillates between -1.0 and 1.0. 
            // We want range: 4095 (OFF) to 2048 (50% Bright)
            // Midpoint: 3072, Amplitude: 1023
            breathe = 3072 + 1023 * cos(2.0f * PI * millis() / 2000.0f);
            writeRGB(breathe, breathe, breathe);
            break;
        
        case 1:
            // Green (Eco / Lowest Power)
            writeRGB(4095, bright, 4095);
            break;
        
        case 2:
            // Blue (Cold / Low Power)
            writeRGB(4095, 4095, bright);
            break;

        case 3:
            // Cyan (Cool / Mild Power)
            writeRGB(4095, (bright / 2), (bright / 2));
            break;

        case 4:
            // Yellow (Warm / High Power)
            writeRGB((bright / 2), (bright / 2), 4095);
            break;

        case 5:
            // Red (Hot / Very High Power)
            writeRGB(bright, 4095, 4095);
            break;
            
        case 6:
            // Purple (Max / Overdrive)
            writeRGB((bright / 2), 4095, (bright / 2));
            break;
        
        default:
            break;
        }
    }
}

void writeRGB(int r, int g, int b)
{
    analogWrite(LEDR, r);
    analogWrite(LEDG, g);
    analogWrite(LEDB, b);
}

void onPulse() {
    unsigned long now = millis();
    latestInterval = now - lastPulseTime;
    lastPulseTime = now;
    pulseCount++;
}

void onHoldOK()
{
    if (isCalibrating)
    {
        // SAVE: Hold > 2s
        if (btn_ok.getHoldTime() > 2000)
        {
            EEPROM.put(0, (uint16_t)minDAC);
            Serial.print("\n>>> SAVED minDAC: "); Serial.println(minDAC);
            writeRGB(4095, 0, 0);
            delay(500); // Cyan Flash
            isCalibrating = false;
        }
    }
    else
    {
        // WALK MODE: Hold > 1s
        if (btn_ok.getHoldTime() > 1000)
        {
            isWalking = true;
        }
    }
}

void onHoldReleaseOK()
{
    isWalking = false; // Stop walking immediately on release
}

void onPressUp()
{
    if (isCalibrating)
    {
        minDAC = min(minDAC + 10, 3000); 
        Serial.print("minDAC: "); Serial.println(minDAC);
    }
    else if (assistLevel < 6)
    {
        assistLevel++;
    }
}

void onPressDown()
{
    if (isCalibrating)
    {
        minDAC = max(minDAC - 10, 200); 
        Serial.print("minDAC: "); Serial.println(minDAC);
    }
    else if (assistLevel > 0)
    {
        assistLevel--;
    }
}