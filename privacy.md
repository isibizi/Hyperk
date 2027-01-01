# Privacy & Technical Note

This note applies to the web flasher and the OTA interface served by supported hardware devices (ESP32, ESP8266, Pico, etc.).

## 1. Cloudflare Workers & GitHub

To bypass CORS and ensure fast access to firmware, requests are routed through **Cloudflare Workers** (proxy + cache).

* Your IP address and technical headers are processed by Cloudflare (our data processor) to fetch data from GitHub.
* We do not store or log this data on our end.

## 2. Privacy-First Analytics

We use **Cloudflare Web Analytics** to monitor performance. It is a privacy-first tool that does not use cookies and does not track individual users.

• [Cloudflare Privacy Policy](https://www.cloudflare.com/privacypolicy/)
• [GitHub Privacy Statement](https://docs.github.com/en/site-policy/privacy-policies/github-privacy-statement)

Processing is based on legitimate interest (Art. 6(1)(f) GDPR) to deliver update functionality.  
Last updated: February 2026
## Daylight fork

The notes above describe the upstream project and its update function on the Settings page. The **Daylight** page of this fork works differently:

* **Check** and **Install Update** make your browser read the release files of this fork from `raw.githubusercontent.com` (GitHub). No Cloudflare Worker is involved, and the device itself contacts nobody.
* The place search sends the name you type from your browser to the Open-Meteo geocoding service.

Nothing is contacted until you press one of these buttons.
