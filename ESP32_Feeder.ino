#include <WiFi.h>
#include "time.h"
#include <Wire.h> 
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h> 
#include <HX711.h>
#include <HTTPClient.h> 

// WiFi infos
const char* ssid     = "wifi_id";
const char* password = "pass";

// Firebase RTDB URL  
const String firebaseURL = "https://firebase.google.com/";  // change to your firebase link

// Pins
const int servo_ = 4; 
const int HX_DT_PIN = 5;
const int HX_SCK_PIN = 18; // NOTE: Pin 18 is also VSPI SCK. Ensure no other SPI devices are connected.

// Time Settings
const long gmtOffset_sec = 10800; // (UTC+3)
const int daylightOffset_sec = 0;

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo myServo; 
HX711 scale;

// Timing
time_t lastSheddingTime = 0; 
const int waitTime = 30;   // 30 sec for observation

bool isReadytoShed = false; 
bool isBowlFull = false; 
bool isProtectionMode = false; 

// saving last 5 meal's avg to calculate anomalies (default set to 30grams)
float lastWeight = 0.0;
float mealHistory[5] = {30.0, 30.0, 30.0, 30.0, 30.0}; 
int mealCounter = 0;
bool abnormalityAlert  = false;
unsigned long alertStart = 0;

// LCD Ekran variables
unsigned long lcdScreenTime = 0;
bool showHour = true; 

// Sendign to firebase
void writeFirebase(String status, float amnt, String tm, String dt) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = firebaseURL + "EatingHabits.json"; 
    
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    
    String jsonData = "{\"Status\":\"" + status + "\", \"Amount\":" + String(amnt, 0) + ", \"Time\":\"" + tm + "\", \"Date\":\"" + dt + "\"}";
    
    int httpResponseCode = http.POST(jsonData);
    if (httpResponseCode > 0) {
      Serial.println("[DATABASE] Data was successfully uploaded to Firebase!");
    } else {
      Serial.print("[DATABASE] Connection Error, Code: ");
      Serial.println(httpResponseCode);
    }
    http.end();
  }
}

void setup() {
  Serial.begin(115200);
  
  lcd.init();
  lcd.backlight();
  lcd.print("WiFi Connecting...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[SUCCESS] WiFi Connected!");
  lcd.clear();
  lcd.print("WiFi Connected");
  delay(2000);
  
  configTime(gmtOffset_sec, daylightOffset_sec, "pool.ntp.org");

  scale.begin(HX_DT_PIN, HX_SCK_PIN);
  scale.set_scale(-205);  
  delay(500); 
  scale.tare(); 
  
  myServo.attach(servo_, 544, 2400); 
  myServo.writeMicroseconds(1500); // Servo is closed first

  lcd.clear();
  
  struct tm timeCheck;
  while (!getLocalTime(&timeCheck)) {
    lcd.setCursor(0, 0);
    lcd.print("Waiting for Time");
    delay(500);
  }

  time(&lastSheddingTime);
  lastSheddingTime = lastSheddingTime - waitTime;
  isBowlFull = true;
  
  // Time / date string formatting
  char tBuffer[12];
  snprintf(tBuffer, sizeof(tBuffer), "%02d/%02d/%04d", timeCheck.tm_mday, timeCheck.tm_mon + 1, timeCheck.tm_year + 1900);
  String openDate = String(tBuffer);

  char sBuffer[9];
  snprintf(sBuffer, sizeof(sBuffer), "%02d:%02d:%02d", timeCheck.tm_hour, timeCheck.tm_min, timeCheck.tm_sec);
  String openTime = String(sBuffer);

  delay(1000);
  writeFirebase("SYSTEM ACTIVATED", 0, openTime, openDate);
  
  if (scale.is_ready()) {
    lastWeight = round(scale.get_units(5)); 
  }

  lcdScreenTime = millis(); // LCD timer starter
}

void loop() {
  struct tm timeinfo;
  time_t time_now;
  time(&time_now);

  String currentTime = "00:00:00";
  String currentDate = "00/00/0000"; 

  if (getLocalTime(&timeinfo)) {
    double secondsPast = difftime(time_now, lastSheddingTime);
    int remainingTime = waitTime - (int)secondsPast;
    if (remainingTime < 0) remainingTime = 0; 

    // Dividing seconds into minutes and seconds
    int minuteLeft = remainingTime / 60;
    int minuteLeftMode = remainingTime % 60;

    //  THE LOGIC BEHIND CHANGING THE SCREEN EVERY 8 SECONDS
    if (millis() - lcdScreenTime >= 8000) {
      showHour = !showHour; 
      lcdScreenTime = millis();             
      lcd.setCursor(0, 0);
      lcd.print("                ");          
    }

    lcd.setCursor(0, 0); 
    if (isProtectionMode) {
      lcd.printf("  st: %02d:%02d:%02d  ", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    } 
    else if (showHour) {
      // "st: HH:MM:SS" -> Total 12 characters + two spaces at the beginning and end = 16 characters, centered.
      lcd.printf("  st: %02d:%02d:%02d  ", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    } 
    else {
      if (!isReadytoShed) {
        // "kl: MM:SS" -> Total 9 characters + 4 spaces at the beginning, 3 spaces at the end = 16 characters, centered.
        lcd.printf("    kl: %02d:%02d   ", minuteLeft, minuteLeftMode);
      } else {
        lcd.print(" READY ");
      }
    }
    
    String sh = (timeinfo.tm_hour < 10) ? "0" + String(timeinfo.tm_hour) : String(timeinfo.tm_hour);
    String sm = (timeinfo.tm_min < 10) ? "0" + String(timeinfo.tm_min) : String(timeinfo.tm_min);
    String ss = (timeinfo.tm_sec < 10) ? "0" + String(timeinfo.tm_sec) : String(timeinfo.tm_sec);
    currentTime = sh + ":" + sm + ":" + ss;

    char tBuffer[12];
    snprintf(tBuffer, sizeof(tBuffer), "%02d/%02d/%04d", timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900);
    currentDate = String(tBuffer);
  }

  if (isProtectionMode == true) {
    lcd.setCursor(0, 1);
    lcd.print("FOOD IS OVER/LOCK"); 
    myServo.writeMicroseconds(1500); 
    delay(1000);
    return; 
  }

  if (scale.is_ready()) {
    float weight = round(scale.get_units(5));
    if (weight == -0.0 || weight < 0.0) weight = 0.0;

    if (!abnormalityAlert ) {
      lcd.setCursor(0, 1); 
      lcd.print("Weight:        ");
      lcd.setCursor(8, 1); 
      lcd.print(weight, 0);
      lcd.print("g ");
    }

    if (weight >= 50.0) {
      isBowlFull = true; 
    }

    // Is food over control
    float consumedAmount = lastWeight - weight;
    
    if (consumedAmount > 10.0 && isReadytoShed == false) {
      float calorieMult = 3.8; 
      float calorie = consumedAmount * calorieMult;

      Serial.println("-----------------------------------");
      Serial.print("[TRACKING] Eaten: ");
      Serial.print(consumedAmount);
      Serial.print("g | calorie : ");
      Serial.print(calorie);
      Serial.println(" kcal");
      Serial.println("-----------------------------------");

      float totalHistory = 0;
      for (int i = 0; i < 5; i++) {
        totalHistory += mealHistory[i];
      }
      float avgAmount = totalHistory / 5.0;

      Serial.printf("[ANALYSIS]   AVG : %.1fg | EATEN : %.1fg\n", avgAmount, consumedAmount);

      if (consumedAmount < (0.5 * avgAmount) || consumedAmount > (1.5 * avgAmount)) {
        Serial.println("[ALERT] Abnormal consumption!");
        abnormalityAlert  = true;
        alertStart = millis(); 
        writeFirebase("Abnormal Consumption", consumedAmount, currentTime, currentDate);
      } else {
        writeFirebase("Normal Consumption", consumedAmount, currentTime, currentDate);
      }

      mealHistory[mealCounter % 5] = consumedAmount;
      mealCounter++;
    }
    
    if (isReadytoShed == false) {
        lastWeight = weight;
    }

    if (abnormalityAlert ) {
      if (millis() - alertStart < 15000) {
        lcd.setCursor(0, 1); 
        lcd.print("ALERT: Abnormal Eating");
      } else {
        abnormalityAlert  = false; 
      }
    }

    double secondsPast = difftime(time_now, lastSheddingTime);
    if (secondsPast >= waitTime && isReadytoShed == false) {
      isReadytoShed = true; 
      Serial.println("\n[Systsm] Wait time over! isReadytoShed = TRUE");
    }

    // SPILLIN ALG.
    if (isReadytoShed == true && weight < 50.0) {  // default : 50 grams (avg for cats)
      
      lcd.setCursor(0, 1);
      lcd.print("SPILLING..");
      
      Serial.println("[MECH] Filling begins. The cap opens to the left....");
      myServo.writeMicroseconds(1700); 
      delay(595); 
      myServo.writeMicroseconds(1500); 

      unsigned long failSafe = millis();
      float startWeight = weight; 
      bool spillStopped = false;

      // Servo stays open while the bowl's weight < 50 grams 
      while (weight < 50.0 && spillStopped == false) {
        
        delay(200); 

        if (scale.is_ready()) {
          weight = round(scale.get_units(3));
          if (weight == -0.0 || weight < 0.0) weight = 0.0;
        }
        
        lcd.setCursor(0, 1);
        lcd.print("Weight:        ");
        lcd.setCursor(8, 1);
        lcd.print(weight, 0);
        lcd.print("g");

        // Fail-safe
        if (millis() - failSafe >= 10000) {
          float totalIncrease = weight - startWeight;
          
          if (totalIncrease < 2.0) { 
            spillStopped = true; 
          } else {
            startWeight = weight;
            failSafe = millis();
          }
        }
      }

      // if the bowl is full turn the servo right (to stop the spill) 
      Serial.println("[MECH] Filling is complete or has stopped. The servo is turning to the right to close...");
      myServo.writeMicroseconds(1300);
      delay(600);
      myServo.writeMicroseconds(1500); 
      Serial.println("[MECH] Servo stopped.");

      if (spillStopped == true && weight < 50.0) {
        isProtectionMode = true; 
        Serial.println("\n[PROTECTION] The reservoir is empty or clogged! The system has been shut down...");
        writeFirebase("SYSTEM LOCKED - FOOD IS OVER", weight, currentTime, currentDate);
      } 
      else {
        isReadytoShed = false; 
        isBowlFull = true; 
        time(&lastSheddingTime); 
        Serial.print("[CLOSED] Reached ");
        Serial.print(weight);
        Serial.println(" grams.\n");
        
        lcd.setCursor(0, 1);
        lcd.print("FOOD IS FILLED ");
        delay(3000); 
        
        writeFirebase("Automatically Filled.", weight, currentTime, currentDate);
        lastWeight = weight; 
      }
    }
  }
  delay(1000); 
}
