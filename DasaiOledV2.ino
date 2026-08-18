#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>
#include <AnimatedGIF.h>
#include "animation.h"

// ─── SEEED STUDIO XIAO ESP32-C3 RAW GPIO PIN CONFIG ─────────
#define TFT_RST   3   // Physical D1  (GPIO 3)
#define TFT_CS    4   // Physical D2  (GPIO 4)
#define TFT_DC    5   // Physical D3  (GPIO 5)
#define TOUCH_PIN 6   // Physical D4  (GPIO 6 - TTP223 SIG)
#define TFT_SCLK  8   // Physical D8  (GPIO 8  - "SCL")
#define TFT_MOSI  10  // Physical D10 (GPIO 10 - "SDA")
// ────────────────────────────────────────────────────────────

// Initialize display driver
Adafruit_GC9A01A tft = Adafruit_GC9A01A(TFT_CS, TFT_DC, TFT_RST);

AnimatedGIF gif;

#define DISPLAY_WIDTH  240
#define DISPLAY_HEIGHT 240
#define TARGET_W 240  
#define TARGET_H 120  

#define X_OFFSET ((DISPLAY_WIDTH - TARGET_W) / 2)
#define Y_OFFSET ((DISPLAY_HEIGHT - TARGET_H) / 2)

// Static buffer in RAM (~57.6 KB)
static uint16_t frameBuffer[TARGET_W * TARGET_H]; 

#define TOTAL_ANIMATIONS 42 
int currentIndex = 1;       
bool forceNext = false;     

int lastTouchState = LOW;
int touchState = LOW;
unsigned long lastDebounceTime = 0;
unsigned long debounceDelay = 50; 

// ============================================================
//  GIF Draw Function (Writes to RAM buffer)
// ============================================================
void GIFDraw(GIFDRAW *pDraw)
{
    uint8_t *s = pDraw->pPixels;
    uint16_t *usPalette = pDraw->pPalette;
    int y = pDraw->iY + pDraw->y;

    if (pDraw->ucDisposalMethod == 2)
    {
        for (int x = 0; x < pDraw->iWidth; x++) {
            if (s[x] == pDraw->ucTransparent) {
                s[x] = pDraw->ucBackground;
            }
        }
        pDraw->ucHasTransparency = 0;
    }

    int yStart = y * TARGET_H / 64;
    int yEnd = (y + 1) * TARGET_H / 64;
    int rowHeight = yEnd - yStart;
    if (rowHeight <= 0) return;

    int scaledWidth = pDraw->iWidth * TARGET_W / 128;
    if (scaledWidth > TARGET_W) scaledWidth = TARGET_W;

    int startX = pDraw->iX * TARGET_W / 128;
    bool hasTrans = pDraw->ucHasTransparency;
    uint8_t transColor = pDraw->ucTransparent;

    for (int tx = 0; tx < scaledWidth; tx++) {
        int origX = tx * pDraw->iWidth / scaledWidth;
        uint8_t c = s[origX];
        
        if (!hasTrans || c != transColor) {
            uint16_t color16 = usPalette[c];
            for (int i = 0; i < rowHeight; i++) {
                int bufY = yStart + i;
                int bufX = startX + tx;
                if (bufX >= 0 && bufX < TARGET_W && bufY >= 0 && bufY < TARGET_H) {
                    frameBuffer[bufY * TARGET_W + bufX] = color16;
                }
            }
        }
    }
}

// ============================================================
//  Input Checker (Serial + TTP223 on D4)
// ============================================================
void checkInputs()
{
    if (Serial.available() > 0)
    {
        String input = Serial.readStringUntil('\n');
        input.trim();        
        input.toLowerCase(); 

        if (input == "jojos") { 
            currentIndex = 43; 
            forceNext = true; 
        } 
        else 
        {
            int val = input.toInt();
            if (val >= 1 && val <= TOTAL_ANIMATIONS) 
            {
                currentIndex = val;
                forceNext = true;
            } 
        }
    }

    int reading = digitalRead(TOUCH_PIN);
    if (reading != lastTouchState) {
        lastDebounceTime = millis();
    }

    if ((millis() - lastDebounceTime) > debounceDelay) {
        if (reading != touchState) {
            touchState = reading;
            if (touchState == HIGH) {
                currentIndex++;
                if (currentIndex > TOTAL_ANIMATIONS) { 
                    currentIndex = 1;
                }
                forceNext = true; 
            }
        }
    }
    lastTouchState = reading;
}

// ============================================================
//  GIF Playback Function
// ============================================================
void playAnimation(uint8_t* gifinput, int size, String animName, bool isIntro = false)
{
    Serial.print("▶️ Playing: ");
    Serial.println(animName);
    
    memset(frameBuffer, 0, sizeof(frameBuffer)); 
    
    if (gif.open(gifinput, size, GIFDraw))
    {
        while (gif.playFrame(true, NULL)) 
        {
            tft.drawRGBBitmap(X_OFFSET, Y_OFFSET, frameBuffer, TARGET_W, TARGET_H);
            yield(); 
            
            if (!isIntro) {
                checkInputs();
                if (forceNext) break;
            }
        }
        gif.close();
    } else {
        Serial.println("❌ Failed to open GIF!");
    }
}

// ============================================================
//  Welcome Banner Screen
// ============================================================
void showWelcomeMessage()
{
    // Clear the area below the face
    tft.fillRect(0, 180, DISPLAY_WIDTH, 60, GC9A01A_BLACK);
    tft.setTextWrap(false);
    tft.setTextColor(GC9A01A_WHITE);
    tft.setTextSize(2);

    const char* line1 = "WELCOME BACK";
    const char* line2 = "WAJDI";
    int16_t x1, y1;
    uint16_t w, h;

    // Centered Line 1
    tft.getTextBounds(line1, 0, 0, &x1, &y1, &w, &h);
    tft.setCursor((DISPLAY_WIDTH - w) / 2, 188);
    tft.print(line1);

    // Centered Line 2
    tft.getTextBounds(line2, 0, 0, &x1, &y1, &w, &h);
    tft.setCursor((DISPLAY_WIDTH - w) / 2, 212);
    tft.print(line2);

    // Display the banner for 2.5 seconds
    delay(2500);

    // Clear whole screen ready for regular faces
    tft.fillScreen(GC9A01A_BLACK);
}

// ============================================================

void setup()
{
    Serial.begin(115200);
    delay(500);

    // Hardware Reset for GC9A01
    pinMode(TFT_RST, OUTPUT);
    digitalWrite(TFT_RST, HIGH);
    delay(50);
    digitalWrite(TFT_RST, LOW);
    delay(100);
    digitalWrite(TFT_RST, HIGH);
    delay(100);

    pinMode(TOUCH_PIN, INPUT);

    // Initialize SPI on XIAO GPIO 8 (SCLK) & GPIO 10 (MOSI)
    SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    
    tft.begin();
    tft.setRotation(0); 
    tft.fillScreen(GC9A01A_BLACK);

    gif.begin(LITTLE_ENDIAN_PIXELS);

    // 1. Play Face 6 as boot animation
    playAnimation((uint8_t*)_6, sizeof(_6), "Intro - Face 6", true);

    // 2. Display "WELCOME BACK WAJDI"
    showWelcomeMessage();

    // 3. Start normal faces starting at Face 1
    currentIndex = 1;
}

void loop()
{
    forceNext = false; 

    switch (currentIndex)
    {
        case 1:  playAnimation((uint8_t*)_1,  sizeof(_1),  "_1");  break;
        case 2:  playAnimation((uint8_t*)_2,  sizeof(_2),  "_2");  break;
        case 3:  playAnimation((uint8_t*)_3,  sizeof(_3),  "_3");  break;
        case 4:  playAnimation((uint8_t*)_4,  sizeof(_4),  "_4");  break;
        case 5:  playAnimation((uint8_t*)_5,  sizeof(_5),  "_5");  break;
        case 6:  playAnimation((uint8_t*)_6,  sizeof(_6),  "_6");  break;
        case 7:  playAnimation((uint8_t*)_7,  sizeof(_7),  "_7");  break;
        case 8:  playAnimation((uint8_t*)_8,  sizeof(_8),  "_8");  break;
        case 9:  playAnimation((uint8_t*)_9,  sizeof(_9),  "_9");  break;
        case 10: playAnimation((uint8_t*)_10, sizeof(_10), "_10"); break;
        case 11: playAnimation((uint8_t*)_11, sizeof(_11), "_11"); break;
        case 12: playAnimation((uint8_t*)_12, sizeof(_12), "_12"); break;
        case 13: playAnimation((uint8_t*)_13, sizeof(_13), "_13"); break;
        case 14: playAnimation((uint8_t*)_14, sizeof(_14), "_14"); break;
        case 15: playAnimation((uint8_t*)_15, sizeof(_15), "_15"); break;
        case 16: playAnimation((uint8_t*)_16, sizeof(_16), "_16"); break;
        case 17: playAnimation((uint8_t*)_17, sizeof(_17), "_17"); break;
        case 18: playAnimation((uint8_t*)_18, sizeof(_18), "_18"); break;
        case 19: playAnimation((uint8_t*)_19, sizeof(_19), "_19"); break;
        case 20: playAnimation((uint8_t*)_20, sizeof(_20), "_20"); break;
        case 21: playAnimation((uint8_t*)_21, sizeof(_21), "_21"); break;
        case 22: playAnimation((uint8_t*)_22, sizeof(_22), "_22"); break;
        case 23: playAnimation((uint8_t*)_23, sizeof(_23), "_23"); break;
        case 24: playAnimation((uint8_t*)_24, sizeof(_24), "_24"); break;
        case 25: playAnimation((uint8_t*)_25, sizeof(_25), "_25"); break;
        case 26: playAnimation((uint8_t*)_26, sizeof(_26), "_26"); break;
        case 27: playAnimation((uint8_t*)_27, sizeof(_27), "_27"); break;
        case 28: playAnimation((uint8_t*)_28, sizeof(_28), "_28"); break;
        case 29: playAnimation((uint8_t*)_29, sizeof(_29), "_29"); break;
        case 30: playAnimation((uint8_t*)_30, sizeof(_30), "_30"); break;
        case 31: playAnimation((uint8_t*)_31, sizeof(_31), "_31"); break;
        case 32: playAnimation((uint8_t*)_32, sizeof(_32), "_32"); break;
        case 33: playAnimation((uint8_t*)_33, sizeof(_33), "_33"); break;
        case 34: playAnimation((uint8_t*)_34, sizeof(_34), "_34"); break;
        case 35: playAnimation((uint8_t*)_35, sizeof(_35), "_35"); break;
        case 36: playAnimation((uint8_t*)_36, sizeof(_36), "_36"); break;
        case 37: playAnimation((uint8_t*)_37, sizeof(_37), "_37"); break;
        case 38: playAnimation((uint8_t*)_38, sizeof(_38), "_38"); break;
        case 39: playAnimation((uint8_t*)_39, sizeof(_39), "_39"); break;
        case 40: playAnimation((uint8_t*)_40, sizeof(_40), "_40"); break;
        case 41: playAnimation((uint8_t*)_41, sizeof(_41), "_41"); break;
        case 42: playAnimation((uint8_t*)_42, sizeof(_42), "_42"); break;
    }
}