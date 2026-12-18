#include "network.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "control.h"
#include "lms.h"
#include "log.h"
#include "sensor.h"
#include "web_page.h"

static WebServer g_server(80);

static void handleStatusRequest(void) {
    sensor_snapshot_t snap;
    sensorGetSnapshot(&snap);
    ControlTelemetry t;
    controlGetTelemetry(&t);
    PidConfig cfg;
    int speed = 0;
    controlLfrGetConfig(&cfg, &speed);

    JsonDocument doc;
    doc["app"] = appGetState();
    doc["lms"] = lmsGetState();
    doc["mode"] = t.mode;
    doc["cal"] = t.calibrating ? 1 : 0;
    doc["caldone"] = t.calibrationDone ? 1 : 0;
    doc["pos"] = snap.position;
    doc["mask"] = snap.active_mask;
    doc["seq"] = snap.seq;
    doc["yaw"] = t.yawRateDps;
    doc["gyro"] = t.gyroOk ? 1 : 0;
    doc["left"] = t.left;
    doc["right"] = t.right;
    doc["integral"] = t.integral;
    doc["kp"] = cfg.kp;
    doc["ki"] = cfg.ki;
    doc["kd"] = cfg.kd;
    doc["speed"] = speed;
    doc["gyro_blend"] = cfg.gyroBlend;
    doc["gyro_scale"] = cfg.gyroScale;
    doc["loop_hz"] = t.loopHz;
    doc["loop_us_max"] = t.loopUsMax;
    doc["overruns"] = t.overruns;
    doc["uptime_ms"] = millis();
    doc["rssi"] = WiFi.RSSI();
    doc["heap"] = ESP.getFreeHeap();

    JsonArray values = doc["values"].to<JsonArray>();
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        values.add(snap.value[i]);
    }

    char json[1536];
    serializeJson(doc, json, sizeof(json));
    g_server.send(200, "application/json", json);
}

static void handleTuneRequest(void) {
    PidConfig cfg;
    int speed = 0;
    controlLfrGetConfig(&cfg, &speed);

    if (g_server.hasArg("kp"))
        cfg.kp = g_server.arg("kp").toFloat();
    if (g_server.hasArg("ki"))
        cfg.ki = g_server.arg("ki").toFloat();
    if (g_server.hasArg("kd"))
        cfg.kd = g_server.arg("kd").toFloat();
    if (g_server.hasArg("speed"))
        speed = g_server.arg("speed").toInt();
    if (g_server.hasArg("gyro_blend"))
        cfg.gyroBlend = g_server.arg("gyro_blend").toFloat();
    if (g_server.hasArg("gyro_scale"))
        cfg.gyroScale = g_server.arg("gyro_scale").toFloat();

    controlLfrSetGains(cfg.kp, cfg.ki, cfg.kd);
    controlLfrSetBaseSpeed(speed);
    controlLfrSetGyro(cfg.gyroBlend, cfg.gyroScale);

    controlLfrGetConfig(&cfg, &speed);

    JsonDocument doc;
    doc["ok"] = true;
    doc["kp"] = cfg.kp;
    doc["ki"] = cfg.ki;
    doc["kd"] = cfg.kd;
    doc["speed"] = speed;
    doc["gyro_blend"] = cfg.gyroBlend;
    doc["gyro_scale"] = cfg.gyroScale;

    char json[220];
    serializeJson(doc, json, sizeof(json));
    g_server.send(200, "application/json", json);
}

static void setupWebRoutes(void) {
    g_server.on("/", HTTP_GET, []() {
        g_server.send_P(200, "text/html", INDEX_HTML);
    });
    g_server.on("/api/status", HTTP_GET, handleStatusRequest);
    g_server.on("/api/tune", HTTP_GET, handleTuneRequest);
    g_server.onNotFound([]() {
        g_server.send(404, "application/json", "{\"error\":\"not found\"}");
    });
}

void netTask(void *arg) {
    (void)arg;
    bool useSta = (strlen(WIFI_SSID) > 0U);

    if (useSta) {
        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.begin(WIFI_SSID, WIFI_PASS);
        logPrintf("WiFi STA connecting to \"%s\"\n", WIFI_SSID);
    } else {
        WiFi.mode(WIFI_AP);
        WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
        logPrintf("WiFi AP \"%s\" up at http://%s/\n", WIFI_AP_SSID,
                  WiFi.softAPIP().toString().c_str());
    }

    setupWebRoutes();
    g_server.begin();
    logPrintf("HTTP telemetry/tuning server started\n");

    bool staConnectedLogged = !useSta;
    uint32_t lastReconnectCheck = 0;

    for (;;) {
        g_server.handleClient();
        logTask();

        if (useSta) {
            uint32_t now = millis();
            if (WiFi.status() == WL_CONNECTED) {
                if (!staConnectedLogged) {
                    staConnectedLogged = true;
                    logPrintf("WiFi connected, dashboard: http://%s/\n",
                              WiFi.localIP().toString().c_str());
                }
            } else if ((uint32_t)(now - lastReconnectCheck) >= 5000U) {
                lastReconnectCheck = now;
                staConnectedLogged = false;
                WiFi.disconnect();
                WiFi.begin(WIFI_SSID, WIFI_PASS);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
