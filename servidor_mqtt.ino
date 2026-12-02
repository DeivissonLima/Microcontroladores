#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include "time.h"

// -----------------------------------------------------------------------------
// Configurações da Rede WiFi
// -----------------------------------------------------------------------------
const char* ssid = "DLS's Wi-Fi";
const char* password = "12345678";

// -----------------------------------------------------------------------------
// Configurações do Broker MQTT
// -----------------------------------------------------------------------------
const char* mqtt_server = "10.46.118.171"; // Substitua pelo seu Broker (ex: EMQX, Mosquitto, HiveMQ)
const int mqtt_port = 1883;
const char* mqtt_user = "";                     // Opcional (se o broker exigir autenticação)
const char* mqtt_pass = "";                     // Opcional

// Tópicos MQTT
const char* topic_temp = "esp32c3/sensores/temperatura";
const char* topic_umid = "esp32c3/sensores/umidade";
const char* topic_data_hora = "esp32c3/sensores/data_hora";

// -----------------------------------------------------------------------------
// Configurações do Servidor NTP e Fuso Horário
// -----------------------------------------------------------------------------
const char* ntpServer = "time1.google.com";
const long gmtOffset_sec = -3 * 3600;          // Horário de Brasília (UTC-3). Ajuste se necessário.
const int daylightOffset_sec = 0;              // Horário de verão em segundos (0 se não houver)

// -----------------------------------------------------------------------------
// Configurações do Sensor DHT11
// -----------------------------------------------------------------------------
#define DHTPIN 4                               // GPIO 4 do ESP32-C3 Mini
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// -----------------------------------------------------------------------------
// Objetos e Variáveis de Controle
// -----------------------------------------------------------------------------
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0;
const unsigned long interval = 10000;          // Intervalo de leitura e envio (10 segundos)

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Conectando em ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi Conectado!");
  Serial.print("Endereço IP: ");
  Serial.println(WiFi.localIP());
}

void reconnect_mqtt() {
  while (!client.connected()) {
    Serial.print("Aguardando conexão MQTT...");
    String clientId = "ESP32C3Client-";
    clientId += String(random(0xffff), HEX);

    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      Serial.println("Conectado ao Broker MQTT!");
    } else {
      Serial.print("Falha na conexão, rc=");
      Serial.print(client.state());
      Serial.println(" Tentando novamente em 5 segundos...");
      delay(5000);
    }
  }
}

String obterDataHoraFormatada() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "Erro NTP";
  }
  char dataHoraStr[25];
  strftime(dataHoraStr, sizeof(dataHoraStr), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(dataHoraStr);
}

void setup() {
  Serial.begin(115200);
  
  // Inicialização do DHT11
  dht.begin();

  // Conexão WiFi
  setup_wifi();

  // Configuração e sincronização do NTP
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Sincronizando horário via NTP...");

  // Configuração MQTT
  client.setServer(mqtt_server, mqtt_port);
}

void loop() {
  if (!client.connected()) {
    reconnect_mqtt();
  }
  client.loop();

  unsigned long now = millis();
  if (now - lastMsg > interval) {
    lastMsg = now;

    // Leitura do DHT11
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    String dataHora = obterDataHoraFormatada();

    if (isnan(t) || isnan(h)) {
      Serial.println("Falha ao ler o sensor DHT11!");
      return;
    }

    // Conversão dos valores para string
    char tempStr[8];
    char umidStr[8];
    dtostrf(t, 4, 1, tempStr);
    dtostrf(h, 4, 1, umidStr);

    // Envio dos dados via MQTT
    client.publish(topic_temp, tempStr);
    client.publish(topic_umid, umidStr);
    client.publish(topic_data_hora, dataHora.c_str());

    // Exibição no Monitor Serial
    Serial.println("--- Dados Enviados ---");
    Serial.print("Data/Hora: ");
    Serial.println(dataHora);
    Serial.print("Temperatura: ");
    Serial.print(tempStr);
    Serial.println(" °C");
    Serial.print("Umidade: ");
    Serial.print(umidStr);
    Serial.println(" %");
  }
}