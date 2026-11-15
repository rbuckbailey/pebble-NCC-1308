var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig);

// Maps Open-Meteo WMO weather codes + is_day flag to the 28-icon Zepp weather set (0..27)
function mapWmoToZepp28(wmo, isDay) {
  switch (wmo) {
    case 0: return isDay ? 0 : 12;              // Clear sky (Day / Night)
    case 1: return isDay ? 1 : 13;              // Mainly clear (Day / Night)
    case 2: return isDay ? 2 : 14;              // Partly cloudy (Day / Night)
    case 3: return 3;                           // Overcast
    case 45:
    case 48: return 11;                         // Fog / Depositing rime fog
    case 51:
    case 53: return 4;                          // Light / Moderate drizzle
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
    case 77: return 9;                          // Heavy snow / Snow grains
    case 80:
    case 81: return isDay ? 17 : 18;            // Rain showers (Day / Night)
    case 82: return 6;                          // Violent rain showers
    case 85:
    case 86: return isDay ? 19 : 20;            // Snow showers (Day / Night)
    case 95: return 10;                         // Thunderstorm
    case 96:
    case 99: return 21;                         // Thunderstorm with hail
    default: return isDay ? 2 : 14;
  }
}

function fetchWeather(pos) {
  var lat = pos.coords.latitude;
  var lon = pos.coords.longitude;
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' + lat +
            '&longitude=' + lon +
            '&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max&temperature_unit=fahrenheit&timezone=auto';

  var xhr = new XMLHttpRequest();
  xhr.onload = function() {
    try {
      var json = JSON.parse(this.responseText);
      var currF = Math.round(json.current.temperature_2m);
      var highF = Math.round(json.daily.temperature_2m_max[0]);
      var isDay = json.current.is_day === 1;
      var iconIdx = mapWmoToZepp28(json.current.weather_code, isDay);

      Pebble.sendAppMessage({
        'KEY_TEMP_CURR': currF,
        'KEY_TEMP_HIGH': highF,
        'KEY_WEATHER_ICON': iconIdx
      });
    } catch (e) {
      console.log('Weather parse error: ' + e);
    }
  };
  xhr.open('GET', url);
  xhr.send();
}

function getLocation() {
  navigator.geolocation.getCurrentPosition(
    fetchWeather,
    function(err) { console.log('Location error: ' + err.message); },
    { timeout: 15000, maximumAge: 1800000 }
  );
}

Pebble.addEventListener('ready', function() {
  getLocation();
});

Pebble.addEventListener('appmessage', function() {
  getLocation();
});