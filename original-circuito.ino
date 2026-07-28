#include <Wire.h>
#include <OneWire.h>
#include <PubSubClient.h>
#include  <ESP8266WiFi.h>//*****************
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include "DHT.h"
#define DHTTYPE DHT22
#define DHTPIN D6 //<-- R10K

// Instancia a las clases OneWire , DallasTemperature y bmp280
OneWire  ds(0);  // on pin D3 (a 4.7K resistor is necessary) 0 = D3
DHT dht(DHTPIN, DHTTYPE);
Adafruit_BMP280 bmp; //Conectados a los pines D1 y D2, la biblioteca se da cuenta que esta conectado a I2C automaticamente

/*==================[internal data declaration]==============================*/

const char* ssid = "R******A";//"WIFI-alumnos"; // red-wifi (SSID)
const char* password = "*****8"; // your Wi-Fi network password

// ThingSpeak-HTTP Settings
//No sirve este dato porque no se usa al momento de usar HTTP
//const int channelID = 575927;
String writeAPIKey = "******"; // write API key for your ThingSpeak Channel
const char* serverthingspeak = "api.thingspeak.com";

//Mosquitto-MQTT Settings
//char* topic = "S22/TT2";
char* servermosquitto = "192.168.3.112"; //IP Server


//Sensor data
float dht_h, dht_t;
float temperaturaActual;
float presionActual, temperaturaPresion;
boolean ds1=false,bmp1=false,dth1=false;
// Timer 
unsigned long previousMillis_Print = 0; 
unsigned long previousMillis_READ = 0;
unsigned long previousMillis_MQTT = 0;
unsigned long previousMillis_ThingSpeak = 0;
const long interval_Print = 1000; 
const long interval_READ = 1000; 
const long interval_MQTT = 3000; 
const long interval_ThingSpeak = 15000; 
const long interval_Init = 30000; 
//Creacion del cliente para el servidor
WiFiClient wifiClient;
PubSubClient client(servermosquitto, 1883, wifiClient);

//Nombre del cliente 
String clientName="Wemos";

/*==================[internal functions declaration]=========================*/

void reconnectMQTT();

void serialConnection();

void wifiConnection();

void MQTTConnection();

void dataReadSensorDs18b20();

void dataReadSensorbmp280();

void dataReadSensordht22();

void publishThingSpeak();

void publishMosquitto();

void dataPrintReadAll();
/*==================[internal data definition]===============================*/
/*==================[internal functions definition]==========================*/

void reconnectMQTT() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT re-connection...");
    if (client.connect((char*) clientName.c_str())) {
      Serial.println("RE-CONNECTED");    }
    else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");    }
  }
}

void serialConnection(){
  Serial.begin(115200);
  delay(10);
  Serial.println();
}

void wifiConnection(){
    Serial.println("Connecting \n"+((String) ssid));
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.print(".");
    }
    Serial.println("\nWiFi connected \n IP address: ");
    Serial.println(WiFi.localIP() );  

}

void MQTTConnection(){
  Serial.print("Connecting "+((String )servermosquitto)+" as "+((String) clientName)+"\n");
  if (client.connect((char*) clientName.c_str())) {
    Serial.println("Connected to MQTT broker \nTopic"+((String) topic));
  }
  else {
    Serial.println("MQTT connect failed \n Will reset and try again...");
    reconnectMQTT();
  }
}

void dataReadSensorDs18b20(float &temperaturaActual){
  byte i,present = 0,data[12],addr[8];
  if ( !ds.search(addr)) 
       { ds.reset_search();return;  }
  ds.reset(),ds.select(addr), ds.write(0x44, 1);       
  present = ds.reset(),ds.select(addr), ds.write(0xBE);      
  for ( i = 0; i < 9; i++) {  data[i] = ds.read();  }
  int16_t raw = (data[1] << 8) | data[0];
  temperaturaActual = (float)raw / 16.0;
  if (temperaturaActual==85 or temperaturaActual==0 or temperaturaActual>125 )
      { ds1=false;}
  else  ds1=true;
  ds.reset_search();   
}

void dataReadSensorbmp280(float &presionActual,float &temperaturaPresion){
  
    temperaturaPresion= bmp.readTemperature();
    presionActual = bmp.readPressure()/100;
    if ((int( presionActual))==793 and (int (temperaturaPresion))==21)  {
          bmp.begin(0x76);
          Serial.println("init bmp----/--- ");
          bmp1=false;    }
    else  bmp1=true;
    if (temperaturaPresion<-140)
          bmp1=false;
}

void dataReadSensordht22 (float &dht_h,float &dht_t)  {
    dht_h = dht.readHumidity();
    dht_t = dht.readTemperature();
    if (2147483647==int (dht_h))
          dth1=false;
    else  dth1=true;       
}
void dataPrintReadAll (float &dht_h,float &dht_t,float &temperaturaActual,float &presionActual,float &temperaturaPresion) {
    Serial.print("invest/ds18b20/Temperature: "+((String)temperaturaActual)+"\n") ;
    Serial.print("invest/dth22__/Temperatura: "+((String) dht_t)+"\n")            ;    
    Serial.print("invest/bmp280_/Temperatura: "+((String)temperaturaPresion)+"\n");    
    Serial.print("invest/dth22/Humedad: "+((String)dht_h)+"\n")                   ;    
    Serial.print("invest/bmp280/pressure: "+((String) presionActual)+"\n")        ;
}

void constructAndSendAPIRequestBody(){
  String  body = "";
  body +=  "field1="+String(temperaturaActual);
  body += "&field2="+String(temperaturaPresion);             
  body += "&field3="+String(dht_t)+"&field4="+String(dht_h); 
  body += "&field5="+String(presionActual);                  
  wifiClient.println("POST /update HTTP/1.1");
  wifiClient.println("Host: api.thingspeak.com");
  wifiClient.println("User-Agent: ESP8266 (nothans)/1.0");
  wifiClient.println("Connection: close");
  wifiClient.println("X-THINGSPEAKAPIKEY: " + writeAPIKey);
  wifiClient.println("Content-Type: application/x-www-form-urlencoded");
  wifiClient.println("Content-Length: " + String(body.length()));
  wifiClient.println("");
  wifiClient.print(body);
  wifiClient.stop();
}

void publishThingSpeak(){
  if (wifiClient.connect(serverthingspeak, 80)) {    
    constructAndSendAPIRequestBody();        
      }
}

void publishMosquitto(){
  if (client.connected()){
     String payload="";
     if (ds1){
          payload+=temperaturaActual;
          if (client.publish("invest/ds18b20/Temperature", (char*) payload.c_str()))
                {  Serial.println("Publish ok");        }
          else  {  Serial.println("Publish failed");    }
          }
    if (dth1){
          payload="";   
          payload+=dht_t;;
          if (client.publish("invest/dth22__/Temperature", (char*) payload.c_str()))
                { Serial.println("Publish ok");         }
          else  { Serial.println("Publish failed");     }
          }
     if (bmp1){
          payload="";
          payload+=temperaturaPresion;
          if (client.publish("invest/bmp280_/Temperature", (char*) payload.c_str())) 
               { Serial.println("Publish ok");          }
          else { Serial.println("Publish failed");      } 
          payload="";
          payload+=presionActual;
          if (client.publish("invest/bmp280/pressure", (char*) payload.c_str()))
               { Serial.println("Publish ok");          }
          else { Serial.println("Publish failed");      } 
          }
    if (dth1){
          payload="";
          payload+=dht_h;
          if (client.publish("invest/dth22/Humedad", (char*) payload.c_str())) 
              { Serial.println("Publish ok");       }
          else {Serial.println("Publish failed");  }
          }
  }
}

void setup(void) {

  serialConnection();
  wifiConnection();
  MQTTConnection();

  dht.begin();
  Wire.begin();
  if (!bmp.begin(0x76)) {
    Serial.println("no BMP detected");
    delay(1000);
  }
}

void loop(void) {
  unsigned long currentMillis = millis();
  
  // serial.print
  if (currentMillis - previousMillis_Print >= interval_Print) {
    previousMillis_Print = currentMillis;
    dataPrintReadAll (dht_h,dht_t,temperaturaActual,presionActual,temperaturaPresion);
    }

  //sensor
  if (currentMillis - previousMillis_READ >= interval_READ) {
    previousMillis_READ = currentMillis;
    dataReadSensorDs18b20(temperaturaActual);
    dataReadSensorbmp280(presionActual,temperaturaPresion);
    dataReadSensordht22 (dht_h,dht_t);
    }
  //if (currentMillis >interval_Init){
  // Mqtt send
  if (currentMillis - previousMillis_MQTT >= interval_MQTT) {
    previousMillis_MQTT = currentMillis;
    reconnectMQTT();
    publishMosquitto();
    }
  //ThingSpeak
  if (currentMillis - previousMillis_ThingSpeak >= interval_ThingSpeak) {
    previousMillis_ThingSpeak= currentMillis;
    publishThingSpeak();
    }
  //}
 
}