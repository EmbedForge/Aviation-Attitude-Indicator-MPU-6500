// Board  ESP32 30pin    
// Display  2,8"  TFT  240xRGBx320
// MPU-6500 (GY-9250 9-Axis Sensor Module MPU9250)  Connection I2C (SDA--D21,SCL--D22)
//
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// TFT Connection (SPI):
// Designation--ESP32 GPIO
// VCC  3.3v	
// GND--GND
#define TFT_CS    5
#define TFT_DC    2
#define TFT_RST   4
// SCK          D18 
// SDI (MOSI)   D23	
// pin SDO (MISO) - No need to plug it in!
// LED	3.3V   (through a 100-ohm resistor for the backlight)


Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);

#define MPU_ADDR 0x68

const int centerX = 160; 
const int centerY = 120;
const int horizonRadius = 60; 

float rollComp = 0;
float pitchComp = 0;
unsigned long lastTime = 0;
const float alpha = 0.98;

struct LineCoords {
  int x1, y1, x2, y2;
};

LineCoords oldLines[3];

void initMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); 
  Wire.write(0x00); 
  Wire.endTransmission();

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1B); 
  Wire.write(0x00); 
  Wire.endTransmission();
}

void readIMUData(float &rollAcc, float &pitchAcc, float &gyroX, float &gyroY) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B); 
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, 14, true);

  if (Wire.available() >= 14) {
    int16_t ax = (Wire.read() << 8) | Wire.read();
    int16_t ay = (Wire.read() << 8) | Wire.read();
    int16_t az = (Wire.read() << 8) | Wire.read();
    Wire.read(); Wire.read(); 
    int16_t gx = (Wire.read() << 8) | Wire.read();
    int16_t gy = (Wire.read() << 8) | Wire.read();
    
    rollAcc  = atan2((float)ay, (float)az) * 180.0 / PI;
    pitchAcc = atan2(-(float)ax, sqrt((float)ay * ay + (float)az * az)) * 180.0 / PI;
    gyroX = (float)gx / 131.0;
    gyroY = (float)gy / 131.0;
  }
}

//Trigonometry for Calculating Inclined Parallel Scale Lines
LineCoords calculateLine(float rollRad, float pitch, float pitchDegOffset, int width) {
  // Conversion factor for pitch degrees to offset pixels (1.5 pixels per degree)
  float totalPitch = pitch + pitchDegOffset;
  int deltaY = (int)(totalPitch * 1.5);

  // We limit the offset so that the guide lines do not intersect the circle of the instrument
  deltaY = constrain(deltaY, -horizonRadius, horizonRadius);

  LineCoords lc;
  // Calculate the offset of the center of the line
  int cx = centerX - (int)(deltaY * sin(rollRad));
  int cy = centerY + (int)(deltaY * cos(rollRad));

  // We calculate the lengths of the line segments to the left and right of its offset center
  lc.x1 = cx - (int)(width * cos(rollRad));
  lc.y1 = cy - (int)(width * sin(rollRad));
  lc.x2 = cx + (int)(width * cos(rollRad));
  lc.y2 = cy + (int)(width * sin(rollRad));
  return lc;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  initMPU();
  tft.begin();
  tft.setRotation(1); 
  tft.fillScreen(ILI9341_BLACK);

  // The outer frame of the interface
  tft.drawRect(0, 0, tft.width(), tft.height(), ILI9341_BLUE);
  tft.drawRect(1, 1, tft.width()-2, tft.height()-2, ILI9341_BLUE);
  
  tft.setCursor(2, 15);  //  
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.print("ADVANCED FLIGHT INSTRUMENT");

    // === UPDATED PITCH SCALE OUTSIDE THE CIRCLE ===
  
// 1. The Sky Zone (Above) — the logical BLUE color
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(148, 40); 
  tft.print("+45"); 
  // Draw a small horizontal scale mark below the number 
  tft.drawFastHLine(centerX - 10, centerY - horizonRadius - 5, 20, ILI9341_CYAN);

  // 2. Earth Zone (Below) — YELLOW
  tft.setTextColor(ILI9341_YELLOW);
  tft.setCursor(148, 190); 
  tft.print("-45"); 
  // Draw a small horizontal scale mark above the number at the bottom
  tft.drawFastHLine(centerX - 10, centerY + horizonRadius + 5, 20, ILI9341_YELLOW);

  // Static Kren marks (to the left and right of the circle)
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(75, 116); tft.print("L");
  tft.setCursor(240, 116); tft.print("R");

  // Base coordinates of the old lines
  for(int i=0; i<3; i++) {
    oldLines[i] = {centerX, centerY, centerX, centerY};
  }

  lastTime = micros();
}

