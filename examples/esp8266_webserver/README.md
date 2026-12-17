# ESP8266 web server example

This standalone PlatformIO project starts an ESP8266 Wi-Fi access point and
serves a small HTML page rendered by ESPTemplate.

## Run

From this directory, build and upload with PlatformIO:

```sh
pio run -t upload
```

Connect to the `ESP8266-ESPTemplate` Wi-Fi network using the password
`12345678`, then open the IP address printed in the serial monitor (usually
`192.168.4.1`).

Change `WIFI_SSID` and `WIFI_PASSWORD` in `src/main.cpp` to customize the
access point credentials. The password must be at least eight characters.
