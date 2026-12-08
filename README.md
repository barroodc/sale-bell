🎄🎄🎄 This is a special gift for my fiancée this Christmas who loves to sell clothes on Depop, Vinted, Poshmark, and eBay. 🎄🎄🎄

---

# The Sale Bell

> A connected desktop companion for multi-marketplace clothing resellers.

**Status:** Active development / pre-MVP · **Target:** December 24, 2026 · **Hardware:** M5Stack Tab5 (ESP32-P4)

The Sale Bell is a rechargeable, Wi-Fi-enabled touchscreen that brings sales, offers, messages, inventory reminders and performance insights from Poshmark, Depop, Vinted and eBay into one place. Its goal is to reduce repetitive phone checking, help prevent double-selling and celebrate selling milestones.

This repository contains design documentation, a JavaScript event-processing backend and functional C++ firmware. The physical device currently supports an interactive touchscreen dashboard, simulated marketplace events, distinct notification sounds, mute controls and Wi-Fi connectivity. Backend-to-device communication and live marketplace integrations are currently pending.

## Product vision

The device will sit on a desk or travel with its owner. A soft blush, cream and sage interface will show weekly sales, marketplace breakdowns, recent activity and items needing attention. Distinct sounds and optional animations will announce events; a quick Work Mode toggle will silence alerts without interrupting data collection.

The companion mobile-friendly web application is a later extension for managing inventory and settings, opening marketplace listings and viewing detailed reports.

## Product concept

![The Sale Bell Product Concept](assets/product-concept.png)

*Concept render of the proposed finished product. Currently in development.*

## Features and scope

| Feature | Delivery target | Notes |
|---|---|---|
| Sale notifications | Level 1 | Marketplace, item and price when available |
| Offer notifications | Level 1, conditional | Depends on supported incoming events |
| Message notifications | Level 1, conditional | Preview optional; hidden in Work Mode |
| Dashboard and notification inbox | Level 1 | Unified activity across four platforms |
| Weekly/monthly reports | Level 1 | Gross item sales and counts |
| Personal bests | Level 1 | Single sale, day, week, month and streak |
| Work/Sleep modes and distinct sounds | Level 1 | Silent data collection continues |
| Battery, Wi-Fi and charging status | Level 1 | Rechargeable desktop/portable operation |
| Listing visibility reminders | Level 1, time permitting | Per-platform schedules and completion tracking |
| Cross-listed inventory and delisting checklist | Level 2 | Explicit listing mapping and manual confirmation |
| Closet Manager and aging inventory | Level 2 | Links, last action timestamps and review queue |
| Companion React application | Level 2 | Mobile-friendly inventory and reports |
| Automated delisting/relisting | Level 3, gated | Only with verified permission and supported API |

Level 1 is the Christmas release target, not a claim that functionality already exists. Level 2 is a stretch goal; Level 3 has no committed delivery date.

## Proposed technology stack

| Layer | Technology |
|---|---|
| Device | M5Stack Tab5 Kit; ESP32-P4 with ESP32-C6 wireless connectivity |
| Firmware | C++ / Arduino; M5Unified and M5GFX |
| Device UI | Native graphics; LVGL optional after a proof of concept |
| Ingestion | JavaScript / Google Apps Script (email, if Gmail is available) |
| Persistence | Private Google Sheets for the MVP |
| Device messaging | Adafruit IO over HTTPS / MQTT with TLS |
| Optional provider | FLUF Connect REST API and webhooks, pending validation |
| Companion UI | React, JavaScript and CSS (planned) |
| Automated testing | Node.js test runner (`node:test`) and strict assertions |
| Version control | Git / GitHub |

## Documentation

| Document | Purpose |
|---|---|
| [Product requirements](docs/requirements.md) | Functional scope, priorities and acceptance criteria |
| [System architecture](docs/architecture.md) | Data flow, event contracts, storage, integrations and security |
| [Device UI specification](docs/device-ui.md) | Screens, interactions, visual direction and modes |
| [Development roadmap](docs/roadmap.md) | Implementation milestones and release gates |
| [Testing and release checklist](docs/testing.md) | Verification plan, edge cases and release criteria |
| [Security and privacy](SECURITY.md) | Credential management, data minimization and reporting |

## Repository structure

```text
sale-bell/
├── README.md
├── SECURITY.md
├── .gitignore
├── assets/                 # Product concepts and visual assets
├── docs/                   # Design and engineering specifications
├── firmware/
│   └── sale_bell/          # Arduino/C++ device software
└── backend/
    ├── src/                # Event processing and validation
    ├── fixtures/           # Synthetic marketplace events
    ├── tests/              # Automated unit tests
    └── package.json
```

## Getting started

### Prerequisites

- Node.js and npm
- Git
- Arduino IDE 2.x
- M5Stack Tab5 development kit (required for firmware testing)
- M5Unified and M5GFX libraries

### Backend setup

Clone the repository:

```bash
git clone https://github.com/barroodc/sale-bell.git
cd sale-bell/backend
npm install
```

Run the marketplace event simulator:

```bash
npm start
```

Run the automated unit tests:

```bash
npm test
```

### Firmware setup

1. Install the M5Stack board package using the [official Tab5 setup guide](https://docs.m5stack.com/en/arduino/m5tab5/program).
2. Install the M5Unified and M5GFX libraries.
3. Open `firmware/sale_bell/sale_bell.ino` in Arduino IDE.
4. Create a local `secrets.h` file inside `firmware/sale_bell/` with the following structure:

   ```cpp
   #pragma once

   const char* WIFI_SSID = "YOUR_WIFI_NAME";
   const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
   ```
5. Connect the Tab5 using a USB-C data cable.
6. Select the appropriate board and port, verify the sketch and upload the firmware.

Never commit Wi-Fi credentials or other sensitive information to the repository.

## Current functionality

- Marketplace event standardization and validation
- Batch event deduplication
- Simulated backend events across four marketplaces
- Interactive touchscreen dashboard
- Distinct notification sounds
- Mute and unmute controls
- Wi-Fi connectivity and connection status
- Modular firmware architecture
- Reusable marketplace event handling
- 17 automated backend unit tests
- Non-blocking Wi-Fi connection monitoring
- Data-driven validation testing across all supported marketplaces

Live marketplace integrations and backend-to-device communication are currently under development.

## Integration and account safety

Email coverage must be tested separately for each marketplace and event type. FLUF is an optional integration under evaluation; its API does not itself prove that every marketplace action is permitted, available in the US or supported without an active computer. Do not purchase a subscription or enable write operations until those questions are resolved. The default workflow is read-only detection and user-confirmed manual actions.

The device is not an official product of, or affiliated with, Poshmark, Depop, Vinted, eBay, FLUF or M5Stack. All example data is fictional. No license is selected yet; the repository owner should decide before public distribution.
