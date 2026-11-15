module.exports = [
  { "type": "heading", "defaultValue": "NCC-1308 Settings" },
  {
    "type": "section",
    "items": [
      {
        "type": "select",
        "messageKey": "KEY_NUMBER_FONT",
        "defaultValue": "0",
        "label": "Number & Telemetry Font",
        "options": [
          { "label": "TNG Credits (Default)", "value": "0" },
          { "label": "TNG Monitors (Condensed)", "value": "1" },
          { "label": "DS9 Credits", "value": "2" },
          { "label": "Custom Imported (.ttf)", "value": "3" }
        ]
      },
      {
        "type": "customTtfImporter",
        "id": "customTtfImporter"
      },
      {
        "type": "select",
        "messageKey": "KEY_CLOCK_FONT_SIZE",
        "defaultValue": "60",
        "label": "Clock Digit Size",
        "options": [
          { "label": "Large (60pt)", "value": "60" },
          { "label": "Standard (48pt)", "value": "48" }
        ]
      },
      {
        "type": "toggle",
        "messageKey": "KEY_SHOW_SECONDS",
        "label": "Show Seconds Dial (Active Screen)",
        "defaultValue": true
      },
      {
        "type": "slider",
        "messageKey": "KEY_IDLE_TIMEOUT",
        "label": "Idle Screen Timeout (Seconds, 0 = Off)",
        "defaultValue": 12,
        "min": 0,
        "max": 60,
        "step": 2
      },
      {
        "type": "toggle",
        "messageKey": "KEY_IDLE_ON_DND",
        "label": "Force Idle Screen During Quiet Time",
        "defaultValue": true
      }
    ]
  },
  {
    "type": "section",
    "items": [
      {
        "type": "slider",
        "messageKey": "KEY_STEP_GOAL",
        "label": "Daily Step Goal (Thousands)",
        "defaultValue": 10,
        "min": 2,
        "max": 30,
        "step": 1
      },
      {
        "type": "toggle",
        "messageKey": "KEY_USE_CELSIUS",
        "label": "Use Celsius (°C)",
        "defaultValue": false
      },
      {
        "type": "toggle",
        "messageKey": "KEY_USE_KM",
        "label": "Use Kilometers (km)",
        "defaultValue": false
      }
    ]
  },
  {
        "type": "toggle",
        "messageKey": "KEY_WEATHER_ICON_BLACK",
        "label": "Use Black Weather Icons",
        "defaultValue": false
  },
  { "type": "submit", "defaultValue": "Save Settings" }
];