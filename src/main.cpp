
#include <Arduino.h>
#include <WiFi.h>
// Need this for the lower level access to set them up.
#include <HardwareSerial.h>

#define LED_PIN 2

#include <ArduinoOTA.h>
//#include <esp_int_wdt.h>
#include <esp_task_wdt.h>
#include <PubSubClient.h>
#include <vector>

#include <WiFi.h>
#define Zimmer "Werkstatt"

HardwareSerial MySerial1(1);
#define irPort MySerial1
HardwareSerial MySerial2(2);
#define irPort2 MySerial2
#define IR_PORT_NAME "MySerial1"
#define DEBUG_PORT Serial
#define IRSerialRX 27
#define IRSerialTX 26
#define IRSerialRX2 32
#define IRSerialTX2 33
#include <sml.h>


int commandNumber=0;

#define DEBUG

#ifdef DEBUG
void DebugPrintf(const char *, ...); //Our printf function
#else
#define DebugPrintf(a) ;
#endif
char *convert(int, int); //Convert integer number into octal, hex, etc.

#if defined Werkstatt
const char *mqtt_server = "192.168.1.21";
#include "../../../wifiPasswd_FDS.h"
#else
const char *mqtt_server = "192.168.178.34";
#include "../../../wifiPasswd.h"
#endif



unsigned long now=0;
int networkTimeout = 0;
bool PingArrived = false;

//WiFiServer server(80);
WiFiClient espClient;
PubSubClient client(espClient);

#ifdef DEBUG
char linebuf[200];
unsigned int linePos = 0;
unsigned int printLine = 0;






void outputChar(char c)
{

  if (linePos < 199)
  {
    linebuf[linePos] = c;
    linePos++;
    linebuf[linePos] = '\0';
  }
  if (c == '\n')
  {
    linePos = 0;
    
    if (WiFi.status() != WL_CONNECTED)
    {
      Serial.print(linebuf);
    }
    else
    {
      if (client.connected())
      {
        char top[50];
        sprintf(top, "Debug/Zaehler/%d", printLine);
        client.publish(top, linebuf);
        printLine++;
        if (printLine > 20)
          printLine = 0;
      }
      else
      {
        Serial.print(linebuf);
      }
    }
    linebuf[0] = '\0';
  }
}
void outputCharp(const char *s)
{
  const char *c;
  for (c = s; *c != '\0'; c++)
  {
    outputChar(*c);
  }
}
void DebugPrintf(const char *format, ...)
{
  const char *traverse;
  int i;
  const char *s;
  char iBuf[20];

  va_list arg;
  va_start(arg, format);

  for (traverse = format; *traverse != '\0'; traverse++)
  {
    while (*traverse != '%' && *traverse != '\0')
    {
      outputChar(*traverse);
      traverse++;
    }
    if (*traverse == '\0')
    {
      break;
    }

    traverse++;

    //Module 2: Fetching and executing arguments
    switch (*traverse)
    {
    case 'c':
      i = va_arg(arg, int); //Fetch char argument
      outputChar(i);
      break;

    case 'd':
      i = va_arg(arg, int); //Fetch Decimal/Integer argument
      if (i < 0)
      {
        i = -i;
        outputChar('-');
      }
      outputCharp(itoa(i, iBuf, 10));
      break;

    case 'o':
      i = va_arg(arg, unsigned int); //Fetch Octal representation
      outputCharp(itoa(i, iBuf, 8));
      break;

    case 's':
      s = va_arg(arg, char *); //Fetch string
      outputCharp(s);
      break;

    case 'x':
      i = va_arg(arg, unsigned int); //Fetch Hexadecimal representation
      outputCharp(itoa(i, iBuf, 16));
      break;
    }
  }

  //Module 3: Closing argument list to necessary clean-up
  va_end(arg);
}

char *convert(int num, int base)
{
  static char Representation[] = "0123456789ABCDEF";
  static char buffer[50];
  char *ptr;

  ptr = &buffer[49];
  *ptr = '\0';

  do
  {
    *--ptr = Representation[num % base];
    num /= base;
  } while (num != 0);

  return (ptr);
}
#endif

void localLoop();

void sendState();

int16_t speed=0;
int16_t speedL=0;
int16_t speedR=0;

void callback(char *topicP, byte *payloadP, unsigned int length)
{
  char topic[200];
  char payload[200];
  strncpy(topic, topicP, 200);
  strncpy(payload, (char *)payloadP, length);
  payload[length] = '\0';
  //unsigned long now = millis();

  DebugPrintf("Message arrived [%s] %s\n", topic, payload);
  if (strcmp(topic, Zimmer"/Zaehler/command") == 0)
  {
    
    if (strcasecmp(payload,"OFF")==0)
    {
      //isOn = false;
    }
  }
  else if (strcmp(topic, Zimmer"/Zaehler/reset") == 0)
  {
    DebugPrintf("reset\n");
    ESP.restart();
  }
  else if (strcmp(topic, "IOT/Ping") == 0)
  {
    networkTimeout = 0;
    PingArrived = true;
  }
}

void sendState()
{
  char buf[50];
  //sprintf(buf, "%3.1f", istTemperatur);
  //client.publish(Zimmer"/Zaehler/ist", buf);
  /*if (heating)
  {
    client.publish(Zimmer"/Zaehler/heating", "ON");
  }
  else
  {
    client.publish(Zimmer"/Zaehler/heating", "OFF");
  }*/
}

void reconnect()
{
#ifdef NO_MQTT
  return;
#endif

  DebugPrintf("Attempting MQTT connection...\n");
  // Attempt to connect
  if (client.connect("Zaehler" Zimmer))
  {
    DebugPrintf("MQTTconnected\n");
    // Once connected, publish an announcement...
    sendState();
    // ... and resubscribe
    client.subscribe(Zimmer"/Zaehler/command");
    client.subscribe(Zimmer"/Zaehler/reset");
    client.subscribe("IOT/Ping");
  }
  else
  {
    DebugPrintf("failed, rc=");
    DebugPrintf("%d", client.state());
    DebugPrintf(" try again in 5 seconds\n");
  }
}

// WARNING: This function is called from a separate FreeRTOS task (thread)!
void WiFiEvent(WiFiEvent_t event) {
  Serial.printf("[WiFi-event] event: %d\n", event);

  switch (event) {
    case ARDUINO_EVENT_WIFI_READY:               Serial.println("WiFi interface ready"); break;
    case ARDUINO_EVENT_WIFI_SCAN_DONE:           Serial.println("Completed scan for access points"); break;
    case ARDUINO_EVENT_WIFI_STA_START:           Serial.println("WiFi client started"); break;
    case ARDUINO_EVENT_WIFI_STA_STOP:            Serial.println("WiFi clients stopped"); break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:       Serial.println("Connected to access point"); break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:    Serial.println("Disconnected from WiFi access point"); break;
    case ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE: Serial.println("Authentication mode of access point has changed"); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.print("Obtained IP address: ");
      Serial.println(WiFi.localIP());
      break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:        Serial.println("Lost IP address and IP address is reset to 0"); break;
    case ARDUINO_EVENT_WPS_ER_SUCCESS:          Serial.println("WiFi Protected Setup (WPS): succeeded in enrollee mode"); break;
    case ARDUINO_EVENT_WPS_ER_FAILED:           Serial.println("WiFi Protected Setup (WPS): failed in enrollee mode"); break;
    case ARDUINO_EVENT_WPS_ER_TIMEOUT:          Serial.println("WiFi Protected Setup (WPS): timeout in enrollee mode"); break;
    case ARDUINO_EVENT_WPS_ER_PIN:              Serial.println("WiFi Protected Setup (WPS): pin code in enrollee mode"); break;
    case ARDUINO_EVENT_WIFI_AP_START:           Serial.println("WiFi access point started"); break;
    case ARDUINO_EVENT_WIFI_AP_STOP:            Serial.println("WiFi access point  stopped"); break;
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:    Serial.println("Client connected"); break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED: Serial.println("Client disconnected"); break;
    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:   Serial.println("Assigned IP address to client"); break;
    case ARDUINO_EVENT_WIFI_AP_PROBEREQRECVED:  Serial.println("Received probe request"); break;
    case ARDUINO_EVENT_WIFI_AP_GOT_IP6:         Serial.println("AP IPv6 is preferred"); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP6:        Serial.println("STA IPv6 is preferred"); break;
    case ARDUINO_EVENT_ETH_GOT_IP6:             Serial.println("Ethernet IPv6 is preferred"); break;
    case ARDUINO_EVENT_ETH_START:               Serial.println("Ethernet started"); break;
    case ARDUINO_EVENT_ETH_STOP:                Serial.println("Ethernet stopped"); break;
    case ARDUINO_EVENT_ETH_CONNECTED:           Serial.println("Ethernet connected"); break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:        Serial.println("Ethernet disconnected"); break;
    case ARDUINO_EVENT_ETH_GOT_IP:              Serial.println("Obtained IP address"); break;
    default:                                    break;
  }
}

// WARNING: This function is called from a separate FreeRTOS task (thread)!
void WiFiGotIP(WiFiEvent_t event, WiFiEventInfo_t info) {
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(IPAddress(info.got_ip.ip_info.ip.addr));
}

void setup() {
  

  Serial.begin(115200);
  DebugPrintf("Startup\n");
  
  irPort.begin(9600,SERIAL_8N1,IRSerialRX,IRSerialTX);
  irPort2.begin(9600,SERIAL_8N1,IRSerialRX2,IRSerialTX2);
  
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);

  WiFi.onEvent(WiFiEvent);
  WiFi.onEvent(WiFiGotIP, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFiEventId_t eventID = WiFi.onEvent(
    [](WiFiEvent_t event, WiFiEventInfo_t info) {
      Serial.print("WiFi lost connection. Reason: ");
      Serial.println(info.wifi_sta_disconnected.reason);
    },
    WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_DISCONNECTED
  );

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED)
  {
    long start = millis();
    while (millis() - start < 500)
    {
      localLoop();
    }
  }

  ArduinoOTA.setPort(8266);
  ArduinoOTA.setHostname("stromzaehler");
  ArduinoOTA.onStart([]()
                     {
                     });
  ArduinoOTA.onEnd([]()
                   {
                     DebugPrintf("\nEnd\n");
                   });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total)
                        {
  esp_task_wdt_reset(); // reset the watchdog
  static int oldpercent = 0;
  int percent = (progress / (total / 100));
  if (oldpercent != percent)
  {
    oldpercent = percent;
    DebugPrintf("Progress: %d %% \n", percent);
  } });

  ArduinoOTA.onError([](ota_error_t error)
                     {
                       DebugPrintf("Error[ %u]: ", error);
                       if (error == OTA_AUTH_ERROR)
                         DebugPrintf("Auth Failed\n");
                       else if (error == OTA_BEGIN_ERROR)
                         DebugPrintf("Begin Failed\n");
                       else if (error == OTA_CONNECT_ERROR)
                         DebugPrintf("Connect Failed\n");
                       else if (error == OTA_RECEIVE_ERROR)
                         DebugPrintf("Receive Failed\n");
                       else if (error == OTA_END_ERROR)
                         DebugPrintf("End Failed\n");
                     });
  ArduinoOTA.begin();

  DebugPrintf("%s\n", WiFi.localIP().toString().c_str());

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
  
#if ESP_ARDUINO_VERSION_MAJOR >= 3

    // Arduino-ESP32 Core 3.x (ESP-IDF 5.x)
    esp_task_wdt_config_t config = {
        .timeout_ms = 25000,
        .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
        .trigger_panic = true
    };

    esp_task_wdt_init(&config);

#else

    // Arduino-ESP32 Core 2.x (ESP-IDF 4.x)
    esp_task_wdt_init(25, true);

#endif
  

}

void reconnectWifi()
{
  bool ledState = false;
  while (WiFi.status() != WL_CONNECTED)
  {
    long start = millis();
    while (millis() - start < 500)
    {
      localLoop();
    }
    ledState = !ledState;
  }
}
long lastReconnectAttempt = 0;
long lastReconnectWifiAttempt = 0;

void loop()
{
  unsigned long now = millis();

  static bool oldState = false;
  if (WiFi.status() != WL_CONNECTED)
  {
    if(oldState == true)
    {
      oldState = false;
    }
    if (now - lastReconnectWifiAttempt > 60000) // every 60 seconds
    {
      lastReconnectWifiAttempt = now;
      // Attempt to reconnect
      reconnectWifi();
    }
  }
  else
  {
    if(oldState == false)
    {
      oldState = true;
    }
  }
  if (!client.connected())
  {
    if (now - lastReconnectAttempt > 10000) // every 10 seconds
    {
      lastReconnectAttempt = now;
      // Attempt to reconnect
      reconnect();
    }
  }
  else
  {
    // Client connected

    client.loop();
  }

  localLoop(); // local updates which have to be done during reconnect as well;
}
#define CODE(x,y,z) (data[0] == x && data[1] =='.' && data[2] == y && data[3] =='.' && data[4] == z && data[5] == '(') 
char numberString[100];
void parseOBIS(char *data, int OBISDataLength)
{
  if(OBISDataLength < 5)
  {
    return;
  }
  if (data[1] != '.' && data[3] != '.')
  {
    return;
  }
  if(CODE('1','8','0'))
  {
    int number = atoi(data+6);

    if (number > 0)
    {
      sprintf(numberString, "%d", number);
      client.publish(Zimmer"/Zaehler/ArbeitVerbrauch", numberString);
      client.publish(Zimmer"/Zaehler/180", numberString);
    }
  }
  if(CODE('1','6','0'))
  {
    float number=0;
    sscanf(data+6,"%f",&number);
    if (number > 0)
    {
      sprintf(numberString, "%f", number);
      client.publish(Zimmer"/Zaehler/LeistungVerbrauch", numberString);
      client.publish(Zimmer"/Zaehler/160", numberString);
    }
  }
  if(CODE('1','6','1'))
  {
    float number=0;
    sscanf(data+6,"%f",&number);
    if (number > 0)
    {
      sprintf(numberString, "%f", number);
      client.publish(Zimmer"/Zaehler/LeistungVerbrauchMax", numberString);
      client.publish(Zimmer"/Zaehler/161", numberString);
    }
  }
  if(CODE('2','8','0'))
  {
    int number = atoi(data+6);
    if (number > 0)
    {
      sprintf(numberString, "%d", number);
      client.publish(Zimmer"/Zaehler/ArbeitEinspeisung", numberString);
      client.publish(Zimmer"/Zaehler/280", numberString);
    }
  }
  if(CODE('2','6','0'))
  {
    float number=0;
    sscanf(data+6,"%f",&number);
    if (number > 0)
    {
      sprintf(numberString, "%f", number);
      client.publish(Zimmer"/Zaehler/LeistungEinspeisung", numberString);
      client.publish(Zimmer"/Zaehler/260", numberString);
    }
  }
  if(CODE('2','6','1'))
  {
    float number=0;
    sscanf(data+6,"%f",&number);
    if (number > 0)
    {
      sprintf(numberString, "%f", number);
      client.publish(Zimmer"/Zaehler/LeistungEinspeisungMax", numberString);
      client.publish(Zimmer"/Zaehler/261", numberString);
    }
  }
}

char OBISData[200];
int OBISDataLength = 0;

// Structure to map OBIS codes to handler functions
typedef struct {
  const unsigned char OBIS[6];
  void (*Handler)();
} OBISHandler;

// Variables to store decoded values
float totalConsumption_kWh = 0.0;
float totalFeedIn_kWh = 0.0;
float currentPower_W = 0.0;
float currentPower2_W = 0.0;

float wtotalConsumption_kWh = 0.0;
float wtotalFeedIn_kWh = 0.0;
float wcurrentPower_W = 0.0;
float wcurrentPower2_W = 0.0;

// --- Handler Functions ---
void handleConsumption() {
  double val = 0;
  smlOBISWh(val); // Parses Wh and converts/scales automatically
  totalConsumption_kWh = val / 1000.0;
  if(totalConsumption_kWh>2.0)
  {
      sprintf(numberString, "%f", totalConsumption_kWh);
      client.publish(Zimmer"/Zaehler/ArbeitVerbrauch", numberString);
      client.publish(Zimmer"/Zaehler/180", numberString);
  }
}

void handleFeedIn() {
  double val = 0;
  smlOBISWh(val);
  totalFeedIn_kWh = val / 1000.0;
  
  if(totalFeedIn_kWh>2.0)
    {
      sprintf(numberString, "%f", totalFeedIn_kWh);
      client.publish(Zimmer"/Zaehler/ArbeitEinspeisung", numberString);
      client.publish(Zimmer"/Zaehler/280", numberString);
    }
}

void handlePower() {
  double val = 0;
  smlOBISW(val); // Parses instantaneous power in Watts
  currentPower_W = val;
  if(val!=0)
  {
      sprintf(numberString, "%f", currentPower_W);
      client.publish(Zimmer"/Zaehler/LeistungVerbrauch", numberString);
      client.publish(Zimmer"/Zaehler/170", numberString);
  }
}

void handlePower2() {
  double val = 0;
  smlOBISW(val); // Parses instantaneous power in Watts
  currentPower2_W = val;
  if(val!=0)
  {
      sprintf(numberString, "%f", currentPower2_W);
      client.publish(Zimmer"/Zaehler/LeistungEinspeisung", numberString);
      client.publish(Zimmer"/Zaehler/270", numberString);
  }
}

void handlePower160() {
  double val = 0;
  smlOBISW(val); // Parses instantaneous power in Watts
  currentPower_W = val;
  if(val!=0)
  {
      sprintf(numberString, "%f", currentPower_W);
      client.publish(Zimmer"/Zaehler/LeistungVerbrauch", numberString);
      client.publish(Zimmer"/Zaehler/160", numberString);
  }
}

// --- Handler Functions ---
void whandleConsumption() {
  double val = 0;
  smlOBISWh(val); // Parses Wh and converts/scales automatically
  wtotalConsumption_kWh = val / 1000.0;
  if(wtotalConsumption_kWh>2.0)
  {
      sprintf(numberString, "%f", wtotalConsumption_kWh);
      client.publish("Wohnung/Zaehler/ArbeitVerbrauch", numberString);
      client.publish("Wohnung/Zaehler/180", numberString);
  }
}

void whandleFeedIn() {
  double val = 0;
  smlOBISWh(val);
  wtotalFeedIn_kWh = val / 1000.0;
  
  if(wtotalFeedIn_kWh>2.0)
    {
      sprintf(numberString, "%f", wtotalFeedIn_kWh);
      client.publish("Wohnung/Zaehler/ArbeitEinspeisung", numberString);
      client.publish("Wohnung/Zaehler/280", numberString);
    }
}

void whandlePower() {
  double val = 0;
  smlOBISW(val); // Parses instantaneous power in Watts
  currentPower_W = val;
  if(val!=0)
  {
      sprintf(numberString, "%f", currentPower_W);
      client.publish("Wohnung/Zaehler/LeistungVerbrauch", numberString);
      client.publish("Wohnung/Zaehler/170", numberString);
  }
}

void whandlePower2() {
  double val = 0;
  smlOBISW(val); // Parses instantaneous power in Watts
  currentPower2_W = val;
  if(val!=0)
  {
      sprintf(numberString, "%f", currentPower2_W);
      client.publish("Wohnung/Zaehler/LeistungEinspeisung", numberString);
      client.publish("Wohnung/Zaehler/270", numberString);
  }
}

void whandlePower160() {
  double val = 0;
  smlOBISW(val); // Parses instantaneous power in Watts
  currentPower_W = val;
  if(val!=0)
  {
      sprintf(numberString, "%f", currentPower_W);
      client.publish("Wohnung/Zaehler/LeistungVerbrauch", numberString);
      client.publish("Wohnung/Zaehler/160", numberString);
  }
}
// --- OBIS Code Lookup Table for DZG Meters ---
// Format: {A, B, C, D, E, F} -> e.g., 1-0:1.8.0*255 is {0x01, 0x00, 0x01, 0x08, 0x00, 0xff}
OBISHandler OBISHandlers[] = {
  {{0x01, 0x00, 0x01, 0x08, 0x00, 0xff}, &handleConsumption}, // 1.8.0: Total Energy Consumed (Bezug)
  {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &handleFeedIn},      // 2.8.0: Total Energy Fed In (Einspeisung)
  {{0x01, 0x00, 0x10, 0x07, 0x00, 0xff}, &handlePower},       // 16.7.0: Current Active Power (Wirkleistung)
  {{0x01, 0x00, 0x01, 0x07, 0x00, 0xff}, &handlePower},       // 1.7.0: Alternative Power OBIS on some DZG firmware
  {{0x01, 0x00, 0x02, 0x07, 0x00, 0xff}, &handlePower2},       // 2.7.0: Alternative Power OBIS on some DZG firmware
  {{0x01, 0x00, 0x01, 0x06, 0x00, 0xff}, &handlePower160},       // 1.6.0: Alternative Power OBIS on some DZG firmware
  {{0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, NULL}                // End marker
};

// --- OBIS Code Lookup Table for DZG Meters ---
// Format: {A, B, C, D, E, F} -> e.g., 1-0:1.8.0*255 is {0x01, 0x00, 0x01, 0x08, 0x00, 0xff}
OBISHandler WOBISHandlers[] = {
  {{0x01, 0x00, 0x01, 0x08, 0x00, 0xff}, &whandleConsumption}, // 1.8.0: Total Energy Consumed (Bezug)
  {{0x01, 0x00, 0x02, 0x08, 0x00, 0xff}, &whandleFeedIn},      // 2.8.0: Total Energy Fed In (Einspeisung)
  {{0x01, 0x00, 0x10, 0x07, 0x00, 0xff}, &whandlePower},       // 16.7.0: Current Active Power (Wirkleistung)
  {{0x01, 0x00, 0x01, 0x07, 0x00, 0xff}, &whandlePower},       // 1.7.0: Alternative Power OBIS on some DZG firmware
  {{0x01, 0x00, 0x02, 0x07, 0x00, 0xff}, &whandlePower2},       // 2.7.0: Alternative Power OBIS on some DZG firmware
  {{0x01, 0x00, 0x01, 0x06, 0x00, 0xff}, &whandlePower160},       // 1.6.0: Alternative Power OBIS on some DZG firmware
  {{0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, NULL}                // End marker
};


void localLoop()
{
  esp_task_wdt_reset(); // reset the watchdog
  now = millis();
  static unsigned long lastWake = now-230000;
  if((now - lastWake)>280000)
  {
    DebugPrintf( "Wakeup\n");
    irPort.write("/?!\r\n"); //wakeup
    irPort2.write("/?!\r\n"); //wakeup
    lastWake = now;
  }
  while (irPort.available()>0)
  {
    char buf[100];
    Serial.print( "available1\n");
    buf[0]=char(irPort.read());
    char incomingByte = buf[0];
    sml_states_t currentState = smlState(incomingByte);

    if (currentState == SML_START) {
      // New SML message frame detected
    } 
    else if (currentState == SML_LISTEND) {
      // Check if the current list entry matches one of our OBIS codes
      for (int i = 0; OBISHandlers[i].Handler != NULL; i++) {
        if (smlOBISCheck(OBISHandlers[i].OBIS)) {
          OBISHandlers[i].Handler();
        }
      }
    } 
    else if (currentState == SML_FINAL) {
      // Complete SML message verified with valid CRC checksum
   /*   DebugPrintf("Total Consumption (1.8.0): ");
      sprintf(numberString, "%f", totalConsumption_kWh);
      DebugPrintf("%s", numberString);
      DebugPrintf(" kWh");

      DebugPrintf("Total Feed-in     (2.8.0): ");
      sprintf(numberString, "%f", totalFeedIn_kWh);
      DebugPrintf("%s", numberString);
      DebugPrintf(" kWh");

      DebugPrintf("Current Power    (16.7.0): ");
      sprintf(numberString, "%f",  currentPower_W);
      DebugPrintf("%s", numberString);
      DebugPrintf(" W");*/
    }
    /*if((buf[0] == '\r') ||(buf[0] == '\n'))
    {
      if(OBISDataLength > 0)
      {
        OBISData[OBISDataLength] = '\0';
        DebugPrintf("OBIS: %s\n", OBISData);
        client.publish(Zimmer"/Zaehler/OBIS", OBISData);
        parseOBIS(OBISData,OBISDataLength);
        OBISDataLength = 0;
      }
    }
    else
    {
      if(OBISDataLength < 199)
      {
        OBISData[OBISDataLength] = buf[0];
        OBISDataLength++;
      }
    }*/
    
  Serial.print( "available2\n");
    if (WiFi.status() == WL_CONNECTED)
    {
    ArduinoOTA.handle();
    }
  }
  
  
  while (irPort2.available()>0)
  {
    char buf[100];
    Serial.print( "available1\n");
    buf[0]=char(irPort2.read());
    char incomingByte = buf[0];
    sml_states_t currentState = smlState(incomingByte);

    if (currentState == SML_START) {
      // New SML message frame detected
    } 
    else if (currentState == SML_LISTEND) {
      // Check if the current list entry matches one of our OBIS codes
      for (int i = 0; WOBISHandlers[i].Handler != NULL; i++) {
        if (smlOBISCheck(WOBISHandlers[i].OBIS)) {
          WOBISHandlers[i].Handler();
        }
      }
    } 
    else if (currentState == SML_FINAL) {
      // Complete SML message verified with valid CRC checksum
   /*   DebugPrintf("Total Consumption (1.8.0): ");
      sprintf(numberString, "%f", totalConsumption_kWh);
      DebugPrintf("%s", numberString);
      DebugPrintf(" kWh");

      DebugPrintf("Total Feed-in     (2.8.0): ");
      sprintf(numberString, "%f", totalFeedIn_kWh);
      DebugPrintf("%s", numberString);
      DebugPrintf(" kWh");

      DebugPrintf("Current Power    (16.7.0): ");
      sprintf(numberString, "%f",  currentPower_W);
      DebugPrintf("%s", numberString);
      DebugPrintf(" W");*/
    }
    
  if (WiFi.status() == WL_CONNECTED)
  {
  ArduinoOTA.handle();
  }
  }
  
  if (WiFi.status() == WL_CONNECTED)
  {
  ArduinoOTA.handle();
  }




  static unsigned long networkMinute = 0;
  if ((now - networkMinute) > 60000)
  {
    networkMinute = now;
    networkTimeout++; // this is reset whenever an mqtt network ping arrives
  }
  if (networkTimeout > 5) // 5 minute timeout
  {
    DebugPrintf("network Timeout %d\n", networkTimeout);
    ESP.restart();
  }

}