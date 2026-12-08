#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <ESP32Servo.h>
#include <time.h>

// wifi to edit
const char* WIFI_NAME     = "YOUR_WIFI_NAME";
const char* WIFI_PASS     = "YOUR_WIFI_PASSWORD";

const int NEEDLE_PIN = 13;
const int ISO_BTN    = 0;
const int DEMO_BTN   = 35;

// weather for columbia's campus (for the sake of the project) 
// users can change their lat, long, timezone in the code based on where they are
const char* WEATHER_URL =
  "https://api.open-meteo.com/v1/forecast?latitude=40.809&longitude=-73.964"
  "&current=shortwave_radiation,cloud_cover,is_day"
  "&daily=sunrise,sunset&timezone=America%2FNew_York&forecast_days=1";

//checks every 15 mins 
const unsigned long CHECK_EVERY = 900000;
// golden hour which is approx 60 min after sunrise / before sunset
const int GOLDEN_MINS = 60;

const uint16_t CREAM = 0xF7BB;
const uint16_t GOLD  = 0xFD20;
const uint16_t GREY  = 0x8C71;

// the dial goes right (bright) to left (dark)
enum Zone { DARK, SUNSET, GLOOMY, CLOUDY, HAZY, SUNNY };
const char* FSTOP[] = { "f/2",  "f/4",    "f/5.6",  "f/8",    "f/11", "f/16"  };
const char* NAME[]  = { "DARK", "SUNSET", "GLOOMY", "CLOUDY", "HAZY", "SUNNY" };
const int   ANGLE[] = { 165,    135,      105,      75,       45,     15      };

// sunny 16: shutter = 1 / ISO
const int ISO[] = { 100, 200, 400, 800 };
const char* SHUTTER[] = { "1/125", "1/250", "1/500", "1/1000" };
// rough estimate for a lit street at f/2
const char* NIGHT_SHUTTER[] = { "1/30", "1/60", "1/125", "1/250" };
int iso = 2;

TFT_eSPI tft = TFT_eSPI();
Servo needle;
int needlePos = 165;

bool gotWeather = false;
// the W/m2
float sunlight = 0;
// percentage
int clouds = 0;
bool daytime = false;
int sunrise = 7 * 60;
int sunset = 16 * 60 + 30;

unsigned long lastCheck = 0;
bool wasGolden = false;
String lastDrawn = "";

// "2026-12-03T16:28" - minutes after midnight
int toMinutes(const char* text) {
  if (strlen(text) < 16) return -1;
  int h = (text[11] - '0') * 10 + (text[12] - '0');
  int m = (text[14] - '0') * 10 + (text[15] - '0');
  return h * 60 + m;
}

//turns mins to e.g "30 min" or "1h 40m" for the golden hour countdown 
String howLong(int m) {
  if (m < 60) return String(m) + " min";
  return String(m / 60) + "h " + String(m % 60) + "m";
}

int timeNow() {
  struct tm t;
  if (!getLocalTime(&t, 100)) return -1;
  return t.tm_hour * 60 + t.tm_min;
}

bool isGoldenHour(int now) {
  bool morning = now >= sunrise && now < sunrise + GOLDEN_MINS;
  bool evening = now >= sunset - GOLDEN_MINS && now < sunset;
  return morning || evening;
}

// Sunny 16 rule (more clouds, the darker the zone)
Zone getZone(bool golden) {
  if (golden) return SUNSET;
  if (!daytime || sunlight < 5) return DARK;
  if (sunlight < 20) return SUNSET;
  if (clouds < 20) return SUNNY;
  if (clouds < 50) return HAZY;
  if (clouds < 85) return CLOUDY;
  return GLOOMY;
}

String countdown(int now, bool golden) {
  if (now < 0) return "getting time...";
  if (golden) {
    int ends = (now < 12 * 60) ? sunrise + GOLDEN_MINS : sunset;
    return "go shoot! ends in " + howLong(ends - now);
  }
  if (now < sunrise) return "golden hour in " + howLong(sunrise - now);
  if (now < sunset - GOLDEN_MINS) return "golden hour in " + howLong(sunset - GOLDEN_MINS - now);
  return "see you at sunrise";
}

// one degree at a time so it sweeps like a real meter
void moveNeedle(int target) {
  while (needlePos != target) {
    if (needlePos < target) needlePos++;
    else needlePos--;
    needle.write(needlePos);
    delay(15);
  }
}

// golden hour alert (swings) across the gold band 4 times, then stop on the sun
void wiggle() {
  for (int i = 0; i < 4; i++) {
    for (int a = 120; a <= 150; a++) { needle.write(a); delay(8); }
    for (int a = 150; a >= 120; a--) { needle.write(a); delay(8); }
  }
  needle.write(135);
  needlePos = 135;
}

void message(String top, String bottom) {
  if (top + bottom == lastDrawn) return;
  lastDrawn = top + bottom;
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(CREAM, TFT_BLACK);
  tft.drawString(top, 120, 55, 2);
  tft.drawString(bottom, 120, 79, 2);
}

// stops the screen from flickering 
void drawScreen(Zone zone, bool golden, String bottom, int light, int cloudPct) {
  String screenInfo = String(zone) + String(golden) + String(iso) + bottom + String(light) + "," + String(cloudPct);
  if (screenInfo == lastDrawn) return;
  lastDrawn = screenInfo;

  // colors
  uint16_t bgColor     = TFT_BLACK;
  uint16_t textColor   = CREAM;
  uint16_t softColor   = GREY;
  uint16_t accentColor = GOLD;
  String title = "LIGHT METER";

  // golden hour flips the screen to gold
  if (golden) {
    bgColor     = GOLD;
    textColor   = TFT_BLACK;
    softColor   = TFT_BLACK;
    accentColor = TFT_BLACK;
    title = "GOLDEN HOUR";
  }

  String shutter = SHUTTER[iso];
  if (zone == DARK) {
    title = "NIGHT GUESS";
    shutter = NIGHT_SHUTTER[iso];
  }

  tft.fillScreen(bgColor);

  // the exposure (left) 
  tft.setTextColor(softColor, bgColor);
  tft.drawString(title, 62, 11, 2);
  tft.setTextColor(textColor, bgColor);
  tft.setFreeFont(&FreeSansBold18pt7b);
  tft.drawString(FSTOP[zone], 62, 50);
  tft.setTextFont(2);
  tft.drawString(shutter, 62, 86, 4);

  // the weather (right) 
  tft.setTextColor(softColor, bgColor);
  tft.drawString("ISO " + String(ISO[iso]), 178, 11, 2);
  tft.setTextColor(accentColor, bgColor);
  tft.drawString(NAME[zone], 178, 44, 4);
  tft.setTextColor(softColor, bgColor);
  tft.drawString("clouds " + String(cloudPct) + "%", 178, 72, 2);
  tft.drawString("light " + String(light) + " W/m2", 178, 90, 2);

  // countdown (bottom)
  tft.drawFastHLine(10, 108, 220, softColor);
  tft.setTextColor(accentColor, bgColor);
  tft.drawString(bottom, 120, 122, 2);
}

bool joinWifi(const char* name, const char* pass) {
  message("Connecting to", name);
  WiFi.disconnect();
  if (strlen(pass) == 0) WiFi.begin(name);
  else WiFi.begin(name, pass);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
    delay(250);
  }
  return WiFi.status() == WL_CONNECTED;
}

bool getWeather() {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.begin(client, WEATHER_URL);
  if (http.GET() != 200) {
    http.end();
    return false;
  }
  String reply = http.getString();
  http.end();

  // turn the reply into data I can read. stops if it didn't come through right
  JsonDocument data;
  DeserializationError error = deserializeJson(data, reply);
  if (error) {
    return false;
  }

  //save parts
  sunlight = data["current"]["shortwave_radiation"] | 0.0;
  clouds   = data["current"]["cloud_cover"] | 0;
  daytime  = data["current"]["is_day"] == 1;
  sunrise  = toMinutes(data["daily"]["sunrise"][0] | "2026-01-01T07:00");
  sunset   = toMinutes(data["daily"]["sunset"][0]  | "2026-01-01T16:30");
  return true;
}

// demo to show the whole process in any weather
void demo() {
  Zone day[]     = { DARK, SUNSET, GLOOMY, CLOUDY, HAZY, SUNNY, HAZY, SUNSET, DARK };
  int fakeLight[] = { 0,   60,     150,    250,    380,  520,   400,  80,     0    };
  int fakeClouds[] = { 10, 10,     95,     70,     35,   5,     40,   15,     15   };

  for (int i = 0; i < 9; i++) {
    bool golden = (day[i] == SUNSET);
    drawScreen(day[i], golden, "demo mode", fakeLight[i], fakeClouds[i]);
    if (golden) wiggle();
    else moveNeedle(ANGLE[day[i]]);
    delay(2500);
  }
  lastDrawn = "";
}

void setup() {
  pinMode(ISO_BTN, INPUT_PULLUP);
  pinMode(DEMO_BTN, INPUT);

  tft.init();
  tft.setRotation(1);
  tft.setTextDatum(MC_DATUM);

  needle.setPeriodHertz(50);
  needle.attach(NEEDLE_PIN, 500, 2400);
  needle.write(needlePos);

  WiFi.mode(WIFI_STA);
  joinWifi(WIFI_NAME, WIFI_PASS);

  configTzTime("EST5EDT,M3.2.0,M11.1.0", "pool.ntp.org");
  gotWeather = getWeather();
  lastCheck = millis();
}

// each press changes the ISO - 100, 200, 400, 800
void loop() {
  if (digitalRead(ISO_BTN) == LOW) {
    iso = (iso + 1) % 4;
    delay(250);
  }

  if (digitalRead(DEMO_BTN) == LOW) {
    demo();
  }

  // check weather every 15 min
  unsigned long wait = gotWeather ? CHECK_EVERY : 30000;
  if (millis() - lastCheck > wait) {
    if (getWeather()) gotWeather = true;
    lastCheck = millis();
  }

  // if no weather, give a message 
  if (!gotWeather) {
    if (WiFi.status() != WL_CONNECTED) message("no WiFi", "check password");
    else message("getting weather", "...");
    return;
  }

  //figuring out the time 
  int now = timeNow();
  bool golden = now >= 0 && isGoldenHour(now);
  Zone zone = getZone(golden);
  String bottom = countdown(now, golden);

  // wiggle once, right when golden hour starts
  if (golden && !wasGolden) {
    drawScreen(zone, true, bottom, sunlight, clouds);
    wiggle();
  }
  wasGolden = golden;

  moveNeedle(ANGLE[zone]);
  drawScreen(zone, golden, bottom, sunlight, clouds);
}
