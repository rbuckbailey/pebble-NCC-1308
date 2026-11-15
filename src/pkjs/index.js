var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var customTtfComponent = require('./custom_font_component');

var clay = new Clay(clayConfig, null, { autoHandleEvents: false });
clay.registerComponent(customTtfComponent);

function sendGlyphSequence(glyphs, idx) {
  if (idx >= glyphs.length) {
    Pebble.sendAppMessage({ 'KEY_CUSTOM_FONT_READY': 1 });
    return;
  }
  var g = glyphs[idx];
  // Pack width, height, and row_bytes into a single 32-bit int
  var meta = (g.w & 0xFF) | ((g.h & 0xFF) << 8) | ((g.rb & 0xFF) << 16);

  Pebble.sendAppMessage(
    {
      'KEY_CUSTOM_GLYPH_IDX': idx,
      'KEY_CUSTOM_GLYPH_META': meta,
      'KEY_CUSTOM_GLYPH_DATA': g.b
    },
    function() {
      sendGlyphSequence(glyphs, idx + 1);
    },
    function(e) {
      console.log('Glyph ' + idx + ' send failed, retrying...', e);
      setTimeout(function() { sendGlyphSequence(glyphs, idx); }, 150);
    }
  );
}

Pebble.addEventListener('showConfiguration', function() {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) return;

  var rawDict = clay.getSettings(e.response, false);
  var customFontJson = rawDict.customTtfImporter ? rawDict.customTtfImporter.value : null;

  var pebbleSettings = clay.getSettings(e.response);
  Pebble.sendAppMessage(pebbleSettings, function() {
    if (customFontJson && customFontJson.length > 10) {
      try {
        var parsed = JSON.parse(customFontJson);
        if (parsed && parsed.glyphs && parsed.glyphs.length === 11) {
          sendGlyphSequence(parsed.glyphs, 0);
        }
      } catch (err) {
        console.log('Custom font parse error: ' + err);
      }
    }
  });
});

// Authentic Zepp OS / Amazfit 28-icon weather index mapping (0.png .. 27.png)
function mapWmoToZepp28(wmo, isDay) {
  switch (wmo) {
    case 0: return isDay ? 0 : 12;              // Clear / Sunny (Day / Night)
    case 1: return isDay ? 1 : 13;              // Mainly clear (Day / Night)
    case 2: return isDay ? 2 : 14;              // Partly cloudy (Day / Night)
    case 3: return 3;                           // Overcast
    case 45:
    case 48: return 11;                         // Fog
    case 51:
    case 53: return 4;                          // Drizzle
    case 55:
    case 56:
    case 57: return 15;                         // Dense / Freezing drizzle
    case 61: return 4;                          // Slight rain
    case 63: return 5;                          // Moderate rain
    case 65: return 6;                          // Heavy rain
    case 66:
    case 67: return 16;                         // Freezing rain
    case 71: return 7;                          // Slight snow
    case 73: return 8;                          // Moderate snow
    case 75:
    case 77: return 9;                          // Heavy snow
    case 80:
    case 81: return isDay ? 17 : 18;            // Rain showers (Day / Night)
    case 82: return 6;                          // Violent rain showers
    case 85:
    case 86: return isDay ? 19 : 20;            // Snow showers (Day / Night)
    case 95: return 10;                         // Thunderstorm
    case 96:
    case 99: return 21;                         // Thunderstorm with hail
    default: return isDay ? 0 : 12;
  }
}

function fetchWeather(pos) {
  var lat = pos.coords.latitude;
  var lon = pos.coords.longitude;
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' + lat +
            '&longitude=' + lon +
            '&current=temperature_2m,weather_code,is_day' +
            '&daily=temperature_2m_min,temperature_2m_max' +
            '&temperature_unit=fahrenheit&timezone=auto&forecast_days=1';

  var xhr = new XMLHttpRequest();
  xhr.onload = function() {
    try {
      var json = JSON.parse(this.responseText);
      // Sending Today's Low & High (swap lowF for Math.round(json.current.temperature_2m) if you prefer Current/High)
      var lowF = Math.round(json.daily.temperature_2m_min[0]);
      var highF = Math.round(json.daily.temperature_2m_max[0]);
      var isDay = json.current.is_day === 1;
      var iconIdx = mapWmoToZepp28(json.current.weather_code, isDay);

      console.log('Weather fetched: Low=' + lowF + 'F, High=' + highF + 'F, WMO=' + json.current.weather_code + ' -> Zepp=' + iconIdx);

      Pebble.sendAppMessage({
        'KEY_TEMP_CURR': lowF,
        'KEY_TEMP_HIGH': highF,
        'KEY_WEATHER_ICON': iconIdx
      });
    } catch (err) {
      console.log('Weather parse error: ' + err);
    }
  };
  xhr.onerror = function() {
    console.log('Weather XHR network error');
  };
  xhr.open('GET', url);
  xhr.send();
}

function getLocation() {
  navigator.geolocation.getCurrentPosition(
    fetchWeather,
    function(err) { console.log('Location error: ' + err.message); },
    { enableHighAccuracy: false, timeout: 15000, maximumAge: 900000 }
  );
}

Pebble.addEventListener('ready', function() {
  getLocation();
});

Pebble.addEventListener('appmessage', function() {
  getLocation();
});