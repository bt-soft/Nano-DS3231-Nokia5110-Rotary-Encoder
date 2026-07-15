#include <Adafruit_GFX.h>
#include <Adafruit_PCD8544.h>
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

// A Nokia 5110 LCD modul csatlakozások (CLK, DIN, D/C, CS, RST)
Adafruit_PCD8544 display = Adafruit_PCD8544(7, 6, 5, 4, 3);

// A DS3231 RTC modul csatlakozások (SDA, SCL) a defaul t I2C buszon keresztül
// történik, így nincs szükség további csatlakozásokra SDA -> A4, SCL -> A5 a
// Nano ATmega328P esetében

// A DS3231 RTC modulból olvasott idő és dátum változók
byte second, minute, hour, w_day, day, month, year;

// DS3231 hőmérséklet olvasásához szükséges változók
byte temperature_msb, temperature_lsb;

//------------------- Rotary Encoder
#include "RotaryEncoder.h"
#define PIN_ENCODER_CLK 2 // clock pin
#define PIN_ENCODER_DT A0 // data pin
#define PIN_ENCODER_SW A1 // switch pin (active LOW)

// Rotary Encoder
RotaryEncoder *pRotaryEncoder;

/**
 * A DS3231 RTC modulból olvasott idő és dátum megjelenítése a Nokia 5110 LCD kijelzőn
 */
void RTC_display() {

    char buffer[24];
    snprintf(buffer, sizeof(buffer), "20%02d-%02d-%02d", year, month, day);
    display.setCursor(12, 8);
    display.print(buffer);
    display.display();

    snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", hour, minute, second);
    display.setCursor(12, 24);
    display.print(buffer);
    display.display();

    // Hőmérséklet megjelenítése a kijelzőn
    float temperature = (int8_t)temperature_msb + ((temperature_lsb >> 6) * 0.25);
    display.setCursor(15, 40);
    display.print(temperature, 2); // 2 tizedesjegy

    display.drawRect(53, 40, 3, 3, BLACK); // A fokjel ( ° )
    display.setCursor(58, 40);
    display.print("C"); // print 'C'
}

/**
 * A Rotary Encoder megszakítási rutinja, amelyet a Timer1 megszakítás hív meg
 * A Rotary Encoder állapotát frissíti a service() metódus hívásával
 */
void encoderISR() { pRotaryEncoder->service(); }

/**
 * Eltelt már annyi idő?
 */
inline bool timeHasPassed(long fromWhen, int howLong) { return millis() - fromWhen >= howLong; }

/**
 * A Rotary Encoder olvasása és az állapotának kiírása a soros monitorra
 */
void readRotary() {
    // Rotary Encoder olvasása
    RotaryEncoder::RotaryEncoderResult rotaryEncoderResult = pRotaryEncoder->readRotaryEncoder();

    // Rotary Encoder gomb állapotának kiírása a soros monitorra
    if (rotaryEncoderResult.buttonState != RotaryEncoder::Open) {
        Serial.print("Button State: ");
        switch (rotaryEncoderResult.buttonState) {
            case RotaryEncoder::Pressed:
                Serial.println("Pressed");
                break;
            case RotaryEncoder::Held:
                Serial.println("Held");
                break;
            case RotaryEncoder::Released:
                Serial.println("Released");
                break;
            case RotaryEncoder::Clicked:
                Serial.println("Clicked");
                break;
            case RotaryEncoder::DoubleClicked:
                Serial.println("Double Clicked");
                break;
            default:
                Serial.println("Unknown");
                break;
        }
    }

    if (rotaryEncoderResult.direction != RotaryEncoder::NONE) {
        Serial.print("Rotary Encoder Direction: ");
        if (rotaryEncoderResult.direction == RotaryEncoder::UP) {
            Serial.println("UP");
        } else if (rotaryEncoderResult.direction == RotaryEncoder::DOWN) {
            Serial.println("DOWN");
        }
    }
}

/**
 * A Nano ATmega328P proci Arduino inicializálása
 */
void setup() {
    Serial.begin(9600); // Soros kommunikáció inicializálása a debugoláshoz

    // Rotary Encoder felhúzása
    pRotaryEncoder = new RotaryEncoder(PIN_ENCODER_CLK, PIN_ENCODER_DT, PIN_ENCODER_SW);
    pRotaryEncoder->setDoubleClickEnabled(true);   // Engedélyezi a dupla kattintás érzékelését a Rotary Encoder gombján
    pRotaryEncoder->setAccelerationEnabled(false); // Letiltja a gyorsulás érzékelését a Rotary Encoder forgatásához
    Timer1.initialize(1000);                       // Timer1 inicializálása 1 ms időzítéssel
    Timer1.attachInterrupt(encoderISR);            // A Rotary Encoder megszakítási rutinjának hozzárendelése a Timer1 megszakításhoz

    Wire.begin(); // I2C busz inicializálása a DS3231 modulhoz

    // LCD kijelző inicializálása
    display.begin();

    // Modulonként hangolni kell a kontrasztot, a legjobb képminőség érdekében!
    display.setContrast(60);

    // Kijelző törlése
    display.clearDisplay();
    display.display();

    // Statikus szöveg kiírása a kijelzőre
    display.setTextSize(1);
    display.setTextColor(BLACK, WHITE);
    display.setCursor(28, 16);
    display.print("Time:");
    display.setCursor(13, 32);
    display.print("Temp:");
    display.display();
}

/**
 * Arduino loop függvénye, amely folyamatosan fut, amíg a program aktív
 */
void loop() {

    // Rotary Encoder olvasása és az állapotának kiírása a soros monitorra
    readRotary();

    static uint32_t lastTimeRead = 0;
    if (timeHasPassed(lastTimeRead, 1000)) { // 1 másodpercenként olvassuk az adatokat a DS3231 modulból

        // A DS3231 RTC modulból olvasott idő és dátum lekérése az I2C buszon keresztül
        Wire.beginTransmission(0x68); // Az I2C protokoll elindítása a DS1307 címével
        Wire.write(0);                // regiszter cím küldése
        Wire.endTransmission(false);  // I2C újraindítás
        Wire.requestFrom(0x68, 7);    // 7 bájt kérése a DS1307-től és az I2C busz
                                      // felszabadítása az olvasás végén

        // A DS3231 modul BCD formátumban adja vissza az időt és a dátumot
        second = Wire.read(); // A másodperc olvasása a 0. regiszterből
        minute = Wire.read(); // A perc olvasása az 1. regiszterből
        hour = Wire.read();   // Az óra olvasása a 2. regiszterből
        w_day = Wire.read();  // A hét napjának olvasása a 3. regiszterből
        day = Wire.read();    // A nap olvasása a 4. regiszterből
        month = Wire.read();  // A hónap olvasása az 5. regiszterből
        year = Wire.read();   // Az év olvasása a 6. regiszterből

        // BCD to decimal konverzió a DS3231 modulból olvasott értékekhez
        second = (second >> 4) * 10 + (second & 0x0F);
        minute = (minute >> 4) * 10 + (minute & 0x0F);
        hour = (hour >> 4) * 10 + (hour & 0x0F);
        day = (day >> 4) * 10 + (day & 0x0F);
        month = (month >> 4) * 10 + (month & 0x0F);
        year = (year >> 4) * 10 + (year & 0x0F);

        // // Idő megjelenítése a soros monitoron
        // Serial.print("Time: ");
        // Serial.print(hour);
        // Serial.print(':');
        // Serial.print(minute);
        // Serial.print(':');
        // Serial.print(second);

        // // dátum megjelenítése a soros monitoron
        // Serial.print(" Date: ");
        // Serial.print(year);
        // Serial.print('-');
        // Serial.print(month);
        // Serial.print('-');
        // Serial.print(day);
        // Serial.println();
        // Serial.println(w_day);

        // Hőmérséklet olvasása a DS3231-ből
        Wire.beginTransmission(0x68);  // Az I2C protokoll elindítása a DS3231 címével
        Wire.write(0x11);              // regiszter cím küldése
        Wire.endTransmission(false);   // I2C újraindítás
        Wire.requestFrom(0x68, 2);     // 2 bájt kérése a DS3231-től és az I2C busz
                                       // felszabadítása az olvasás végén
        temperature_msb = Wire.read(); // hőmérséklet MSB olvasása
        temperature_lsb = Wire.read(); // hőmérséklet LSB olvasása

        // Serial.print("Temperature: ");
        // Serial.print(temperature_msb, DEC);
        // Serial.print('.');
        // Serial.print((temperature_lsb >> 6) * 25, DEC); // a hőmérséklet LSB 2 bitjének átalakítása tizedesjegyre
        // Serial.println(" C");

        RTC_display(); // print time & date
    }
}
