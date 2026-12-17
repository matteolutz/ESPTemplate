#include <Arduino.h>
#include <ESPTemplate.h>
#include <WebServer.h>
#include <WiFi.h>

#include "html_templates.h"

namespace
{
constexpr char WIFI_SSID[] = "ESP32-ESPTemplate";
constexpr char WIFI_PASSWORD[] = "12345678";

WebServer server(80);

void handleRoot()
{
  auto client = server.client();
  // HttpStream sends the response and closes this client when it goes out of scope.
  esptemplate::HttpStream response(client);
  // The generated renderer fills the uptime placeholder in web/index.html.
  render_INDEX_HTML(response, millis() / 1000);
}
}

void setup()
{
  Serial.begin(115200);

  // Run as an access point so no existing Wi-Fi network is needed.
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_SSID, WIFI_PASSWORD))
  {
    Serial.println("Failed to start Wi-Fi access point.");
    return;
  }

  server.on("/", HTTP_GET, handleRoot);
  server.begin();

  Serial.print("Open http://");
  Serial.println(WiFi.softAPIP());
}

void loop()
{
  server.handleClient();
}
