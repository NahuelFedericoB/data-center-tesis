#include <Wire.h>
#include <OneWire.h>
#include <ESP8266WiFi.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include "DHT.h"

/*==================[ Configuraciones y Constantes ]==============================*/
constexpr uint8_t DHT_PIN = D6; // <-- R10K
constexpr uint8_t DHT_TYPE = DHT22;
constexpr uint8_t ONE_WIRE_PIN = 0; // Pin D3

constexpr char* SSID = "R******A";
constexpr char* PASSWORD = "*****8";

// ThingSpeak HTTP Settings
const String WRITE_API_KEY = "******";
constexpr char* SERVER_THINGSPEAK = "api.thingspeak.com";

// Tiempos (Timers)
constexpr unsigned long INTERVAL_PRINT = 1000; 
constexpr unsigned long INTERVAL_READ = 1000; 
constexpr unsigned long INTERVAL_THINGSPEAK = 15000; 

/*==================[ Instancias ]================================================*/
OneWire ds(ONE_WIRE_PIN);  
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_BMP280 bmp; 

WiFiClient wifiClient;

/*==================[ Estado Global (Agrupado) ]==================================*/
struct SensorData {
  float dsTemp = 0.0;
  float bmpTemp = 0.0;
  float bmpPres = 0.0;
  float dhtTemp = 0.0;
  float dhtHum = 0.0;
  
  bool dsValid = false;
  bool bmpValid = false;
  bool dhtValid = false;
} sensors;

// Timers
unsigned long previousMillisPrint = 0; 
unsigned long previousMillisRead = 0;
unsigned long previousMillisThingSpeak = 0;

/*==================[ Funciones Auxiliares ]======================================*/

void serialConnection() {
  Serial.begin(115200);
  delay(10);
  Serial.println();
}

void wifiConnection() {
  Serial.printf("Connecting to: %s\n", SSID);
  WiFi.begin(SSID, PASSWORD);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("\nWiFi connected");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());  
}

/*==================[ Lectura de Sensores ]=======================================*/

void dataReadSensorDs18b20() {
  byte data[12], addr[8];
  
  if (!ds.search(addr)) { 
    ds.reset_search();
    return;  
  }
  
  ds.reset(); ds.select(addr); ds.write(0x44, 1);       
  ds.reset(); ds.select(addr); ds.write(0xBE);      
  
  for (byte i = 0; i < 9; i++) {  
    data[i] = ds.read();  
  }
  
  int16_t raw = (data[1] << 8) | data[0];
  sensors.dsTemp = (float)raw / 16.0;
  
  if (sensors.dsTemp == 85.0 || sensors.dsTemp == 0.0 || sensors.dsTemp > 125.0) { 
    sensors.dsValid = false;
  } else {
    sensors.dsValid = true;
  }
  ds.reset_search();   
}

void dataReadSensorbmp280() {
  sensors.bmpTemp = bmp.readTemperature();
  sensors.bmpPres = bmp.readPressure() / 100.0;
  
  if (int(sensors.bmpPres) == 793 && int(sensors.bmpTemp) == 21) {
    bmp.begin(0x76);
    Serial.println("init bmp----/--- ");
    sensors.bmpValid = false;    
  } else {
    sensors.bmpValid = true;
  }
  
  if (sensors.bmpTemp < -140.0) {
    sensors.bmpValid = false;
  }
}

void dataReadSensordht22() {
  sensors.dhtHum = dht.readHumidity();
  sensors.dhtTemp = dht.readTemperature();
  
  if (isnan(sensors.dhtHum) || isnan(sensors.dhtTemp)) {
    sensors.dhtValid = false;
  } else {
    sensors.dhtValid = true;       
  }
}

/*==================[ Procesamiento de Datos ]====================================*/

void dataPrintReadAll() {
  Serial.printf("invest/ds18b20/Temperature: %.2f\n", sensors.dsTemp);
  Serial.printf("invest/dth22__/Temperatura: %.2f\n", sensors.dhtTemp);    
  Serial.printf("invest/bmp280_/Temperatura: %.2f\n", sensors.bmpTemp);    
  Serial.printf("invest/dth22/Humedad: %.2f\n", sensors.dhtHum);    
  Serial.printf("invest/bmp280/pressure: %.2f\n", sensors.bmpPres);
  Serial.println("---------------------------------");
}

void constructAndSendAPIRequestBody() {
  String body = "field1=" + String(sensors.dsTemp) +
                "&field2=" + String(sensors.bmpTemp) +
                "&field3=" + String(sensors.dhtTemp) + 
                "&field4=" + String(sensors.dhtHum) +
                "&field5=" + String(sensors.bmpPres);
                  
  wifiClient.println("POST /update HTTP/1.1");
  wifiClient.println("Host: api.thingspeak.com");
  wifiClient.println("User-Agent: ESP8266 (nothans)/1.0");
  wifiClient.println("Connection: close");
  wifiClient.println("X-THINGSPEAKAPIKEY: " + WRITE_API_KEY);
  wifiClient.println("Content-Type: application/x-www-form-urlencoded");
  wifiClient.println("Content-Length: " + String(body.length()));
  wifiClient.println("");
  wifiClient.print(body);
  wifiClient.stop();
}

void publishThingSpeak() {
  if (wifiClient.connect(SERVER_THINGSPEAK, 80)) {    
    constructAndSendAPIRequestBody();        
  }
}

/*==================[ Setup & Loop ]==============================================*/

void setup() {
  serialConnection();
  wifiConnection();

  dht.begin();
  Wire.begin();
  if (!bmp.begin(0x76)) {
    Serial.println("no BMP detected");
    delay(1000);
  }
}

void loop() {
  unsigned long currentMillis = millis();
  
  // Imprimir en consola
  if (currentMillis - previousMillisPrint >= INTERVAL_PRINT) {
    previousMillisPrint = currentMillis;
    dataPrintReadAll();
  }

  // Leer sensores
  if (currentMillis - previousMillisRead >= INTERVAL_READ) {
    previousMillisRead = currentMillis;
    dataReadSensorDs18b20();
    dataReadSensorbmp280();
    dataReadSensordht22();
  }

  // Enviar a ThingSpeak
  if (currentMillis - previousMillisThingSpeak >= INTERVAL_THINGSPEAK) {
    previousMillisThingSpeak = currentMillis;
    publishThingSpeak();
  }
}