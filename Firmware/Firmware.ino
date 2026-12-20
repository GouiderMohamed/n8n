#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// ===================== CONFIGURATION WIFI =====================
const char* WIFI_SSID     = "YOUR_SSID";      // à remplacer par votre SSID local
const char* WIFI_PASSWORD = "YOUR_PASSWORD";  // à remplacer par votre mot de passe local

// ===================== CONFIGURATION MQTT =====================
const char* MQTT_BROKER   = "broker.hivemq.com";
const int   MQTT_PORT     = 1883;
const char* TOPIC_DATA    = "oliveraie/esp32/data";
const char* TOPIC_CMD     = "oliveraie/esp32/cmd";
const char* ZONE_NAME     = "Parcelle_A_Oliviers";

// ===================== BROCHES (PINS) =========================
const int PIN_SOIL_SENSOR = 34; // Entrée analogique (capteur humidité capacitif)
const int PIN_RELAY_PUMP  = 26; // Sortie vers le module relais de la pompe
const int PIN_LED_ON = 23; // LED 1 : Statut WiFi / MQTT
const int PIN_LED_OFF   = 27; // LED 2 : État de la pompe
// Mettre à 'false' quand les vrais capteurs sont branchés
const bool MODE_SIMULATION = true;

// Intervalle d'envoi des données (ex: toutes les 60 secondes pour tester)
// En production, mets 30 * 60 * 1000UL (30 minutes)
const unsigned long INTERVAL_ENVOI_MS = 60000UL;

// ===================== VARIABLES GLOBALES =====================
WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long dernierEnvoi = 0;
bool pompeActive = false;
unsigned long debutPompe = 0;
unsigned long dureePompeMs = 0;

// ===================== CONNEXION WIFI =========================
void connecterWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Connexion au WiFi : ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connecté ! IP : " + WiFi.localIP().toString());
}

// ===================== GESTION DE LA POMPE ====================
void activerPompe(int dureeMin) {
  if (dureeMin <= 0) {
    arreterPompe();
    return;
  }
  pompeActive = true;
  debutPompe = millis();
  dureePompeMs = (unsigned long)dureeMin * 60000UL;

  digitalWrite(PIN_RELAY_PUMP, HIGH); // Mettre LOW si ton relais est "Active LOW"
  digitalWrite(PIN_LED_ON, HIGH);     // LED ON allumée
  digitalWrite(PIN_LED_OFF, LOW);     // LED OFF éteinte

  Serial.printf(">> POMPE ACTIVEE pour %d min\n", dureeMin);
}

void arreterPompe() {
  pompeActive = false;
  dureePompeMs = 0;

  digitalWrite(PIN_RELAY_PUMP, LOW);  // Mettre HIGH si ton relais est "Active LOW"
  digitalWrite(PIN_LED_ON, LOW);      // LED ON éteinte
  digitalWrite(PIN_LED_OFF, HIGH);    // LED OFF allumée

  Serial.println(">> POMPE ARRETEE");
}

// ===================== RECEPTION MQTT (n8n -> ESP32) ==========
void callbackMQTT(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.printf("Commande reçue [%s] : %s\n", topic, message.c_str());

  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, message);
  if (error) {
    Serial.print("Erreur parsing JSON : ");
    Serial.println(error.c_str());
    return;
  }

  const char* action = doc["action"] | "OFF";
  int dureeMin = doc["duree_min"] | 0;

  if (strcmp(action, "ON") == 0 && dureeMin > 0) {
    activerPompe(dureeMin);
  } else {
    arreterPompe();
  }
}

// ===================== CONNEXION MQTT =========================
void connecterMQTT() {
  while (!mqttClient.connected()) {
    String clientId = "ESP32_Oliveraie_" + String(random(0xffff), HEX);
    Serial.print("Connexion MQTT...");
    if (mqttClient.connect(clientId.c_str())) {
      Serial.println(" connecté !");
      mqttClient.subscribe(TOPIC_CMD);
      Serial.printf("Abonné au topic : %s\n", TOPIC_CMD);
    } else {
      Serial.printf(" échec (rc=%d), nouvel essai dans 5s\n", mqttClient.state());
      delay(5000);
    }
  }
}

// ===================== LECTURE DES CAPTEURS ===================
float lireHumiditeSol() {
  if (MODE_SIMULATION) {
    return 28.5; // Valeur sèche pour tester le déclenchement
  }
  int brut = analogRead(PIN_SOIL_SENSOR);
  // Calibration typique capteur capacitif (à ajuster selon ton capteur : sec ≈ 3200, eau ≈ 1400)
  float humidite = map(brut, 3200, 1400, 0, 100);
  return constrain(humidite, 0.0, 100.0);
}

float lireTempSol() {
  if (MODE_SIMULATION) {
    return 26.2;
  }
  // Remplacer ici par la lecture DS18B20 si branchée
  return 25.0;
}

// ===================== ENVOI MQTT (ESP32 -> n8n) ==============
void publierDonnees() {
  float humidite = lireHumiditeSol();
  float tempSol  = lireTempSol();

  StaticJsonDocument<256> doc;
  doc["humidite_sol"] = round(humidite * 10.0) / 10.0;
  doc["temp_sol"]     = round(tempSol * 10.0) / 10.0;
  doc["zone"]         = ZONE_NAME;

  char buffer[256];
  serializeJson(doc, buffer);

  if (mqttClient.publish(TOPIC_DATA, buffer)) {
    Serial.printf("Données publiées [%s] : %s\n", TOPIC_DATA, buffer);
  } else {
    Serial.println("Erreur de publication MQTT !");
  }
}

// ===================== SETUP & LOOP ===========================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY_PUMP, OUTPUT);
  arreterPompe();

  connecterWiFi();
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(callbackMQTT);
  connecterMQTT();
  pinMode(PIN_LED_ON, OUTPUT);
  pinMode(PIN_LED_OFF, OUTPUT);
  digitalWrite(PIN_LED_ON, LOW);
  digitalWrite(PIN_LED_OFF, LOW);
  // Premier envoi immédiat au démarrage
  publierDonnees();
  dernierEnvoi = millis();
}

void loop() {
  connecterWiFi();
  if (!mqttClient.connected()) {
    connecterMQTT();
  }
  mqttClient.loop();

  // Arrêt automatique de la pompe après la durée demandée par Gemini
  if (pompeActive && (millis() - debutPompe >= dureePompeMs)) {
    Serial.println("Fin du cycle d'irrigation programmé.");
    arreterPompe();
  }

  // Envoi périodique des données
  if (millis() - dernierEnvoi >= INTERVAL_ENVOI_MS) {
    publierDonnees();
    dernierEnvoi = millis();
  }
}