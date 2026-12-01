/*
  Casa Inteligente (HydroCasa) - Monitoramento de Vazão
  ESP32 + 2 sensores de vazão Hall + LittleFS + WebServer

  SENSOR PADRÃO (exemplo): YF-S201
  - VCC -> 5V
  - GND -> GND
  - SINAL sensor 1 -> GPIO 25
  - SINAL sensor 2 -> GPIO 26

  ATENÇÃO:
  1) Confirme o modelo/calibração dos seus sensores antes da apresentação.
  2) Nunca ligue uma saída de 5 V diretamente a um GPIO do ESP32.
  3) O fator de calibração PULSES_PER_LITER é configurável.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <esp_system.h>
#include <cstring>
#include "FlowSample.h"
#include "SnapshotDate.h"

#if __has_include("DeviceSecrets.h")
#include "DeviceSecrets.h"
#else
constexpr char WIFI_SSID[] = "";
constexpr char WIFI_PASS[] = "";
constexpr char PANEL_PASSWORD[] = "";
#endif

constexpr char PANEL_USER[] = "hydrocasa";
constexpr char SNAPSHOT_DATE_HEADER[] = "X-HydroCasa-Date";
constexpr char DAILY_PATH[] = "/daily.csv";
constexpr char PREVIOUS_DAILY_PATH[] = "/daily.previous.csv";
constexpr size_t MAX_DAILY_BYTES = 64 * 1024;
constexpr size_t MIN_FREE_BYTES = 16 * 1024;
constexpr uint32_t SNAPSHOT_INTERVAL_MS = 60 * 1000;

#define FLOW1_PIN 25
#define FLOW2_PIN 26

// YF-S201 costuma ser usado com ~450 pulsos/L como ponto inicial.
// Faça a calibração real e altere este valor se necessário.
volatile uint32_t pulses1 = 0;
volatile uint32_t pulses2 = 0;

const float TEST_MULTIPLIER = 150.0f;

const float PULSES_PER_LITER_1 = 450.0f / TEST_MULTIPLIER;
const float PULSES_PER_LITER_2 = 450.0f / TEST_MULTIPLIER;

WebServer server(80);

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

String bootId;
bool filesystemReady = false;
uint32_t lastSnapshotAttempt = 0;
int lastSnapshotStatus = 0;

FlowSample flow1;
FlowSample flow2;

void readPulses(uint32_t& p1, uint32_t& p2) {
  portENTER_CRITICAL(&mux);
  p1 = pulses1;
  p2 = pulses2;
  portEXIT_CRITICAL(&mux);
}

void updateFlows() {
  uint32_t p1, p2;
  readPulses(p1, p2);
  const uint32_t now = millis();
  flow1.update(now, p1, PULSES_PER_LITER_1);
  flow2.update(now, p2, PULSES_PER_LITER_2);
}

void IRAM_ATTR flow1ISR() {
  portENTER_CRITICAL_ISR(&mux);
  pulses1++;
  portEXIT_CRITICAL_ISR(&mux);
}

void IRAM_ATTR flow2ISR() {
  portENTER_CRITICAL_ISR(&mux);
  pulses2++;
  portEXIT_CRITICAL_ISR(&mux);
}

bool requirePanelAccess() {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  if (server.header("Authorization").startsWith("Digest ") &&
      server.authenticate(PANEL_USER, PANEL_PASSWORD)) {
    return true;
  }
  server.requestAuthentication(DIGEST_AUTH, "HydroCasa", "Acesso restrito ao HydroCasa.");
  return false;
}

int appendDailySnapshot(const String& dateKey) {
  if (!filesystemReady) return 503;

  uint32_t p1, p2;
  readPulses(p1, p2);
  const String line = dateKey + ";" + String(p1 / PULSES_PER_LITER_1, 4) + ";" +
                      String(p2 / PULSES_PER_LITER_2, 4) + "\n";
  if (LittleFS.totalBytes() < LittleFS.usedBytes() + line.length() + MIN_FREE_BYTES) {
    return 507;
  }

  if (LittleFS.exists(DAILY_PATH)) {
    File current = LittleFS.open(DAILY_PATH, FILE_READ);
    if (!current) return 500;
    const bool needsRotation = current.size() + line.length() > MAX_DAILY_BYTES;
    current.close();
    if (needsRotation && !LittleFS.rename(DAILY_PATH, PREVIOUS_DAILY_PATH)) return 500;
  }

  File file = LittleFS.open(DAILY_PATH, FILE_APPEND);
  if (!file) return 500;
  const bool written = file.print(line) == line.length();
  file.close();
  return written ? 200 : 500;
}

void handleDaily() {
  if (!requirePanelAccess()) return;

  // Um cabeçalho personalizado exige preflight de outro site. O ESP32 não
  // habilita CORS. O navegador informa apenas a data, nunca os volumes.
  const String dateKey = server.header(SNAPSHOT_DATE_HEADER);
  if (!isSnapshotDate(dateKey.c_str(), dateKey.length())) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"data invalida\"}");
    return;
  }

  const uint32_t now = millis();
  if (lastSnapshotStatus == 0 || now - lastSnapshotAttempt >= SNAPSHOT_INTERVAL_MS) {
    lastSnapshotAttempt = now;
    lastSnapshotStatus = appendDailySnapshot(dateKey);
  }
  server.send(lastSnapshotStatus, "application/json", lastSnapshotStatus == 200
      ? "{\"ok\":true}"
      : "{\"ok\":false,\"error\":\"falha ao gravar snapshot\"}");
}

void sendDailyFile(const char* path, const char* filename) {
  if (!requirePanelAccess()) return;
  if (!filesystemReady) {
    server.send(503, "text/plain", "Historico indisponivel");
    return;
  }
  if (!LittleFS.exists(path)) {
    server.send(200, "text/plain", "");
    return;
  }

  File file = LittleFS.open(path, FILE_READ);
  if (!file) {
    server.send(500, "text/plain", "Falha ao abrir o historico");
    return;
  }

  server.sendHeader("Content-Disposition", String("attachment; filename=\"") + filename + "\"");
  server.streamFile(file, "text/plain");
  file.close();
}

void handlePanel() {
  if (!requirePanelAccess()) return;

  server.sendHeader("X-Frame-Options", "SAMEORIGIN");
  File file = filesystemReady ? LittleFS.open("/index.html", FILE_READ) : File();
  if (!file) {
    server.send(503, "text/plain", "Painel indisponivel. Envie os arquivos LittleFS.");
    return;
  }
  server.streamFile(file, "text/html");
  file.close();
}

void handleLive() {
  if (!requirePanelAccess()) return;

  uint32_t p1, p2;
  readPulses(p1, p2);

  float liters1 = p1 / PULSES_PER_LITER_1;
  float liters2 = p2 / PULSES_PER_LITER_2;

  String json = "{";
  json += "\"ok\":true,";
  json += "\"device_id\":\"" + WiFi.macAddress() + "\",";
  json += "\"session_id\":\"" + bootId + "\",";
  json += "\"uptime_ms\":" + String(millis()) + ",";
  json += "\"pulses1\":" + String(p1) + ",";
  json += "\"pulses2\":" + String(p2) + ",";
  json += "\"liters1\":" + String(liters1, 4) + ",";
  json += "\"liters2\":" + String(liters2, 4) + ",";
  json += "\"flow1_lpm\":" + String(flow1.litersPerMinute, 4) + ",";
  json += "\"flow2_lpm\":" + String(flow2.litersPerMinute, 4);
  json += "}";

  server.send(200, "application/json", json);
}

void handleConfig() {
  if (!requirePanelAccess()) return;

  String json = "{";
  json += "\"sensor1_pulses_per_liter\":" + String(PULSES_PER_LITER_1, 2) + ",";
  json += "\"sensor2_pulses_per_liter\":" + String(PULSES_PER_LITER_2, 2) + ",";
  json += "\"sensor1_pin\":" + String(FLOW1_PIN) + ",";
  json += "\"sensor2_pin\":" + String(FLOW2_PIN);
  json += "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(FLOW1_PIN, INPUT_PULLUP);
  pinMode(FLOW2_PIN, INPUT_PULLUP);

  flow1.reset(millis());
  flow2.reset(millis());

  attachInterrupt(digitalPinToInterrupt(FLOW1_PIN), flow1ISR, RISING);
  attachInterrupt(digitalPinToInterrupt(FLOW2_PIN), flow2ISR, RISING);

  if (std::strlen(WIFI_SSID) == 0 || std::strlen(WIFI_PASS) < 8 || std::strlen(PANEL_PASSWORD) < 24 ||
      std::strcmp(WIFI_PASS, PANEL_PASSWORD) == 0) {
    Serial.println("Configure DeviceSecrets.h com a rede Wi-Fi e uma senha exclusiva para o painel.");
    return;
  }

  filesystemReady = LittleFS.begin(false);
  if (!filesystemReady) {
    Serial.println("ERRO: LittleFS nao inicializou. Verifique a particao sem apagar o historico.");
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  bootId = String(esp_random(), HEX) + "-" + String(esp_random(), HEX);

  Serial.print("Conectando ao Wi-Fi");
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi nao conectado. O site ainda pode ser usado localmente se a rede for corrigida.");
  }

  if (!MDNS.begin("hydrocasa")) {
  Serial.println("Erro ao iniciar o mDNS!");
  } else {
  Serial.println("mDNS iniciado! Pode aceder a http://hydrocasa.local");
  }

  const char* requestHeaders[] = {SNAPSHOT_DATE_HEADER};
  server.collectHeaders(requestHeaders, 1);
  server.on("/api/live", HTTP_GET, handleLive);
  server.on("/api/config", HTTP_GET, handleConfig);
  server.on("/api/daily", HTTP_POST, handleDaily);
  server.on("/api/daily.csv", HTTP_GET, []() { sendDailyFile(DAILY_PATH, "daily.csv"); });
  server.on("/api/daily.previous.csv", HTTP_GET, []() {
    sendDailyFile(PREVIOUS_DAILY_PATH, "daily.previous.csv");
  });

  server.on("/", HTTP_GET, handlePanel);
  server.on("/index.html", HTTP_GET, handlePanel);

  // A lista abaixo publica apenas os arquivos estáticos usados pelo painel.
  server.serveStatic("/simulador.html", LittleFS, "/simulador.html");
  server.serveStatic("/style.css", LittleFS, "/style.css");
  server.serveStatic("/app.js", LittleFS, "/app.js");
  server.serveStatic("/consumption.js", LittleFS, "/consumption.js");
  server.serveStatic("/hydrocasa-symbol.png", LittleFS, "/hydrocasa-symbol.png");
  server.serveStatic("/hydrocasa-logo.png", LittleFS, "/hydrocasa-logo.png");
  server.serveStatic("/hero.css", LittleFS, "/hero.css");
  server.serveStatic("/mobile.css", LittleFS, "/mobile.css");
  server.serveStatic("/tour.css", LittleFS, "/tour.css");
  server.serveStatic("/tour.js", LittleFS, "/tour.js");
  server.serveStatic("/alertas.js", LittleFS, "/alertas.js");
  server.serveStatic("/alertas-ui.js", LittleFS, "/alertas-ui.js");
  server.serveStatic("/alertas.css", LittleFS, "/alertas.css");
  server.serveStatic("/dashboard-ux.js", LittleFS, "/dashboard-ux.js");
  server.serveStatic("/dashboard-ux.css", LittleFS, "/dashboard-ux.css");
  server.serveStatic("/system-improvements.css", LittleFS, "/system-improvements.css");
  server.serveStatic("/demo-overlay.css", LittleFS, "/demo-overlay.css");
  server.serveStatic("/demo-overlay.js", LittleFS, "/demo-overlay.js");
  server.serveStatic("/hydrocasa-og.svg", LittleFS, "/hydrocasa-og.svg");
  server.serveStatic("/icon-alerta.svg", LittleFS, "/icon-alerta.svg");
  server.serveStatic("/icon-perfil.svg", LittleFS, "/icon-perfil.svg");
  server.serveStatic("/visual-fixtures-temporary.css", LittleFS, "/visual-fixtures-temporary.css");
  server.serveStatic("/visual-fixtures-temporary.js", LittleFS, "/visual-fixtures-temporary.js");
  server.serveStatic("/consumption-status.css", LittleFS, "/consumption-status.css");
  server.serveStatic("/consumption-status.js", LittleFS, "/consumption-status.js");
  server.serveStatic("/alertas-config.js", LittleFS, "/alertas-config.js");
  server.serveStatic("/financas.js", LittleFS, "/financas.js");
  server.serveStatic("/pdf-simples.js", LittleFS, "/pdf-simples.js");
  server.serveStatic("/relatorio.js", LittleFS, "/relatorio.js");
  server.serveStatic("/relatorio.css", LittleFS, "/relatorio.css");
  server.serveStatic("/perfil.js", LittleFS, "/perfil.js");
  server.serveStatic("/perfil.css", LittleFS, "/perfil.css");
  server.serveStatic("/ajuda.js", LittleFS, "/ajuda.js");
  server.serveStatic("/atividades.js", LittleFS, "/atividades.js");
  server.serveStatic("/atividades.css", LittleFS, "/atividades.css");
  server.serveStatic("/inicio.js", LittleFS, "/inicio.js");
  server.serveStatic("/inicio.css", LittleFS, "/inicio.css");

  server.onNotFound([]() {
    server.send(404, "text/plain", "404 - recurso nao encontrado");
  });

  server.begin();
  Serial.println("Servidor HTTP iniciado.");
}

void loop() {
  updateFlows();
  server.handleClient();
}
