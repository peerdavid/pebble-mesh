var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var plugins = require('./plugins');
var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

// Default configuration
var config = {
  location: '', // Empty = use GPS, otherwise use static location
  colorTheme: 'dark',  // Default to dark theme (dark/light/dynamic)
  stepGoal: 10000, // Default step goal
  temperatureUnit: 'celsius', // Default temperature unit (celsius/fahrenheit)
  enableAnimations: false, // Default to animations enabled
  layoutUpperLeft: 0,   // INFO_TYPE_WEATHER
  layoutUpperRight: 1,  // INFO_TYPE_TEMPERATURE
  layoutLowerLeft: 2,   // INFO_TYPE_STEPS
  layoutLowerRight: 3,  // INFO_TYPE_BATTERY
  disconnectPosition: 0, // 0 = disabled, 1-4 = UL/UR/LL/LR
  forecastDuration: 0, // 0=5s, 1=10s, 2=forever
  forecastFlickMode: 2, // 0=disabled, 1=single flick, 2=double flick
  enableMesh: true, // Show mesh dot pattern
  dateFormat: ' %a %d', // strftime format pattern for date display
  lightBoxColor: 'gray', // Box behind the time, same color as the background = no box
  darkBoxColor: 'black',
  darkShowBorder: true, // Show border in dark theme
  vibrateOnDisconnect: false, // Vibrate on connect/disconnect
  lightBgColor: 'white', // Background color for light theme (named enum color)
  darkBgColor: 'black', // Background color for dark theme (named enum color)
  leadingZero: true, // 12h time: show 07:30 instead of 7:30
  showQuietTime: true, // Show a small moon while Quiet Time is on
  nextAlarm: '1', // Next alarm: 0 = off, 1 = next to the date, 2 = bottom
  rainLine: false, // Show when it rains instead of the location
  stepRing: false, // The outer ring shows the step progress (round watches)
  calmQuietTime: false, // Show only time, date and alarm during Quiet Time
  translateDate: false, // Day and month names in the language of the watch
  hourlyBuzz: false, // A short tap at the start of every hour
  customRefreshMinutes: 30, // How often the custom data is fetched
  customUrl: '', // URL to fetch custom data from
  customRegexLine1: '', // regex to extract the big line; empty = whole page is line 1
  customRegexLine2: '' // regex to extract the small line; empty = no second line
};

// Background colors are a fixed enum of named colors; the watch receives the
// index. Must match the BgColor enum in src/c/config.h.
var BG_COLOR_ENUM = {
  white: 0,
  black: 1,
  red: 2,
  green: 3,
  blue: 4,
  yellow: 5,
  gray: 6
};

// Values saved by older versions (free-form hex ints) fail this check and
// fall back to the defaults.
function isValidBgColor(name) {
  return BG_COLOR_ENUM[name] !== undefined;
}

// Color watches use a color picker instead of the named colors. A picked color
// is stored as '#rrggbb', next to the names in the same setting.
var BG_COLOR_HEX = {
  white: 0xFFFFFF,
  black: 0x000000,
  red: 0xFF0000,
  green: 0x00FF00,
  blue: 0x0000FF,
  yellow: 0xFFFF00,
  gray: 0xAAAAAA
};

function isPickedBgColor(value) {
  return /^#[0-9a-f]{6}$/.test(value || '');
}

function pickedBgColor(rgb) {
  return '#' + ('000000' + Number(rgb).toString(16)).slice(-6);
}

function bgColorToRgb(value) {
  return isPickedBgColor(value) ? parseInt(value.substring(1), 16) : BG_COLOR_HEX[value];
}

// The watch takes either a BgColor enum value or, for a picked color, the
// color itself as a GColor8 byte (0b11rrggbb, so always above the enum).
function bgColorToWatch(value) {
  if (!isPickedBgColor(value)) return BG_COLOR_ENUM[value];
  var rgb = bgColorToRgb(value);
  return 0xC0 | ((rgb >> 22) & 3) << 4 | ((rgb >> 14) & 3) << 2 | ((rgb >> 6) & 3);
}

// Load saved configuration
if (localStorage.getItem('WEATHER_LOCATION_CONFIG')) {
  config.location = localStorage.getItem('WEATHER_LOCATION_CONFIG');
}
if (localStorage.getItem('COLOR_THEME')) {
  config.colorTheme = localStorage.getItem('COLOR_THEME');
}
if (localStorage.getItem('STEP_GOAL')) {
  config.stepGoal = parseInt(localStorage.getItem('STEP_GOAL')) || config.stepGoal;
}
if (localStorage.getItem('TEMPERATURE_UNIT')) {
  config.temperatureUnit = localStorage.getItem('TEMPERATURE_UNIT');
}
if (localStorage.getItem('ENABLE_ANIMATIONS')) {
  config.enableAnimations = (localStorage.getItem('ENABLE_ANIMATIONS') === 'true');
}
if (localStorage.getItem('LAYOUT_UPPER_LEFT') !== null) {
  config.layoutUpperLeft = parseInt(localStorage.getItem('LAYOUT_UPPER_LEFT'));
}
if (localStorage.getItem('LAYOUT_UPPER_RIGHT') !== null) {
  config.layoutUpperRight = parseInt(localStorage.getItem('LAYOUT_UPPER_RIGHT'));
}
if (localStorage.getItem('LAYOUT_LOWER_LEFT') !== null) {
  config.layoutLowerLeft = parseInt(localStorage.getItem('LAYOUT_LOWER_LEFT'));
}
if (localStorage.getItem('LAYOUT_LOWER_RIGHT') !== null) {
  config.layoutLowerRight = parseInt(localStorage.getItem('LAYOUT_LOWER_RIGHT'));
}
if (localStorage.getItem('DISCONNECT_POSITION') !== null) {
  config.disconnectPosition = parseInt(localStorage.getItem('DISCONNECT_POSITION'));
}
if (localStorage.getItem('WEATHER_FORECAST_DURATION') !== null) {
  config.forecastDuration = parseInt(localStorage.getItem('WEATHER_FORECAST_DURATION'));
}
if (localStorage.getItem('WEATHER_FORECAST_FLICK_MODE') !== null) {
  config.forecastFlickMode = parseInt(localStorage.getItem('WEATHER_FORECAST_FLICK_MODE'));
}
if (localStorage.getItem('ENABLE_MESH') !== null) {
  config.enableMesh = (localStorage.getItem('ENABLE_MESH') === 'true');
}
if (localStorage.getItem('DATE_FORMAT') !== null) {
  config.dateFormat = localStorage.getItem('DATE_FORMAT');
}
if (localStorage.getItem('DARK_SHOW_BORDER') !== null) {
  config.darkShowBorder = (localStorage.getItem('DARK_SHOW_BORDER') === 'true');
}
if (localStorage.getItem('VIBRATE_ON_DISCONNECT') !== null) {
  config.vibrateOnDisconnect = (localStorage.getItem('VIBRATE_ON_DISCONNECT') === 'true');
}
['LIGHT', 'DARK'].forEach(function(theme) {
  var saved = localStorage.getItem(theme + '_BG_COLOR_ENUM');
  if (isValidBgColor(saved) || isPickedBgColor(saved)) {
    config[theme.toLowerCase() + 'BgColor'] = saved;
  }
});
// Older versions had no box in the dark theme, and a switch for the light one
config.darkBoxColor = config.darkBgColor;
if (localStorage.getItem('LIGHT_SHOW_BACKGROUND') === 'false') {
  config.lightBoxColor = config.lightBgColor;
}
['LIGHT', 'DARK'].forEach(function(theme) {
  var saved = localStorage.getItem(theme + '_BOX_COLOR_ENUM');
  if (isValidBgColor(saved) || isPickedBgColor(saved)) {
    config[theme.toLowerCase() + 'BoxColor'] = saved;
  }
});
if (localStorage.getItem('LEADING_ZERO') !== null) {
  config.leadingZero = (localStorage.getItem('LEADING_ZERO') === 'true');
}
if (localStorage.getItem('SHOW_QUIET_TIME') !== null) {
  config.showQuietTime = (localStorage.getItem('SHOW_QUIET_TIME') === 'true');
}
if (localStorage.getItem('NEXT_ALARM') !== null) {
  config.nextAlarm = localStorage.getItem('NEXT_ALARM');
}
if (localStorage.getItem('RAIN_LINE') !== null) {
  config.rainLine = (localStorage.getItem('RAIN_LINE') === 'true');
}
if (localStorage.getItem('STEP_RING') !== null) {
  config.stepRing = (localStorage.getItem('STEP_RING') === 'true');
}
if (localStorage.getItem('CALM_QUIET_TIME') !== null) {
  config.calmQuietTime = (localStorage.getItem('CALM_QUIET_TIME') === 'true');
}
if (localStorage.getItem('TRANSLATE_DATE') !== null) {
  config.translateDate = (localStorage.getItem('TRANSLATE_DATE') === 'true');
}
if (localStorage.getItem('HOURLY_BUZZ') !== null) {
  config.hourlyBuzz = (localStorage.getItem('HOURLY_BUZZ') === 'true');
}
if (localStorage.getItem('CUSTOM_REFRESH') !== null) {
  config.customRefreshMinutes = parseInt(localStorage.getItem('CUSTOM_REFRESH')) || 30;
}
if (localStorage.getItem('CUSTOM_URL') !== null) {
  config.customUrl = localStorage.getItem('CUSTOM_URL');
}
if (localStorage.getItem('CUSTOM_REGEX_1') !== null) {
  config.customRegexLine1 = localStorage.getItem('CUSTOM_REGEX_1');
}
if (localStorage.getItem('CUSTOM_REGEX_2') !== null) {
  config.customRegexLine2 = localStorage.getItem('CUSTOM_REGEX_2');
}

// Variables to store weather data
var weatherData = {
  temperature: '--',
  location: 'Loading...',
  condition: -1,  // Weather code for condition
  is_day: true,   // Default to true (day)
  sunriseMinute: null,   // Sunrise in minutes after midnight, null = unknown
  daylightMinutes: null, // Minutes from sunrise to sunset
  rain: { start: 0, end: 0 }, // See findRain
  hourlyTemps: '',   // Comma-separated 12h hourly temperatures
  hourlyPrecip: '',  // Comma-separated 12h hourly precipitation probabilities
  forecast: [
    { temp: 0, condition: -1 },  // now
    { temp: 0, condition: -1 },  // +1d (tomorrow)
    { temp: 0, condition: -1 }   // +2d (day after)
  ]
};

// Function to get coordinates for a city name
function getCoordinatesForCityAndFetchWeather(cityName) {
  console.log('Getting coordinates for: ' + cityName);
  
  var url = 'https://geocoding-api.open-meteo.com/v1/search?name=' + 
            encodeURIComponent(cityName) + '&count=1&language=en&format=json';
  
  console.log('Geocoding URL: ' + url);
  
  var xhr = new XMLHttpRequest();
  xhr.onreadystatechange = function() {
    if (xhr.readyState === 4) {
      if (xhr.status === 200) {
        try {
          var response = JSON.parse(xhr.responseText);
          console.log('Geocoding response: ' + xhr.responseText);
          
          if (response.results && response.results.length > 0) {
            var result = response.results[0];
            var latitude = result.latitude;
            var longitude = result.longitude;
            var locationName = result.name || cityName;
            
            console.log('Found coordinates: ' + latitude + ',' + longitude + ' for ' + locationName);
            weatherData.location = locationName;
            
            // Now get weather data for these coordinates
            getWeatherData(latitude, longitude);
          } else {
            console.log('No results found for city: ' + cityName);
            // Only the status, so the forecast on the watch is kept
            enqueueMessage('not found', {
              'WEATHER_TEMPERATURE': 'N/A',
              'WEATHER_LOCATION': cityName + ' Not Found',
              'WEATHER_CONDITION': -1,
              'RAIN_START': 0,
              'RAIN_END': 0
            });
          }
        } catch (e) {
          console.log('Geocoding JSON parse error: ' + e.message);
          sendWeatherError('Parse Error');
        }
      } else {
        console.log('Geocoding request failed with status: ' + xhr.status);
        sendWeatherError('Geocode Error');
      }
    }
  };
  
  xhr.open('GET', url, true);
  xhr.timeout = 10000;
  xhr.ontimeout = function() {
    console.log('Geocoding request timed out');
    sendWeatherError('Timeout');
  };
  xhr.onerror = function() {
    console.log('Geocoding request network error');
    sendWeatherError('Net Error');
  };
  xhr.send();
}

function isCustomDataNeeded() {
  return [config.layoutUpperLeft, config.layoutUpperRight, config.layoutLowerLeft, config.layoutLowerRight]
    .some(function(v) { return v === 9; });
}

// Main function to fetch weather for configured location
function fetchWeatherForLocation() {
  console.log('Fetching weather for configured location: ' + config.location);

  // If location is empty or not set, use GPS
  if (!config.location || config.location.trim() === '') {
    console.log('No static location configured, using GPS');
    getLocationAndFetchWeather();
  } else {
    console.log('Using static location: ' + config.location);
    getCoordinatesForCityAndFetchWeather(config.location);
  }
}

// Function to get current GPS location and fetch weather
function getLocationAndFetchWeather() {
  console.log('Getting GPS location...');
  
  navigator.geolocation.getCurrentPosition(
    function(pos) {
      var latitude = pos.coords.latitude;
      var longitude = pos.coords.longitude;
      console.log('GPS coordinates: ' + latitude + ',' + longitude);
      // Get city name from reverse geocoding and then get weather
      getReverseGeocodingAndFetchWeather(latitude, longitude);
    },
    function(err) {
      console.log('GPS location error: ' + err.message);
      sendWeatherError('GPS Error');
    },
    {
      timeout: 15000,
      maximumAge: 60000
    }
  );
}

// Function to get city name from coordinates and fetch weather
function getReverseGeocodingAndFetchWeather(latitude, longitude) {
  console.log('Getting city name for coordinates: ' + latitude + ',' + longitude);
  
  // Use OpenStreetMap Nominatim for reverse geocoding
  var url = 'https://api.bigdatacloud.net/data/reverse-geocode-client?latitude=' + latitude + '&longitude=' + longitude;

  console.log('Reverse geocoding URL: ' + url);
  
  var xhr = new XMLHttpRequest();
  xhr.onreadystatechange = function() {
    if (xhr.readyState === 4) {
      if (xhr.status === 200) {
        try {
          var response = JSON.parse(xhr.responseText);
          console.log('Reverse geocoding response: ' + xhr.responseText);
          
          if (response) {
            // Try to get city, town, village, or locality
            var locationName = response.city || 
                             response.locality || 
                             response.countryName ||
                             'GPS Loc';
            weatherData.location = locationName;
            console.log('Found location name: ' + weatherData.location);
          } else {
            console.log('No location name found, using GPS coordinates');
            weatherData.location = 'GPS Loc';
          }
        } catch (e) {
          console.log('Reverse geocoding JSON parse error: ' + e.message);
          weatherData.location = 'GPS Loc';
        }
        
        // Now get weather data for these coordinates
        getWeatherData(latitude, longitude);
      } else {
        console.log('Reverse geocoding request failed with status: ' + xhr.status);
        weatherData.location = 'GPS Loc';
        // Still get weather data even if reverse geocoding failed
        getWeatherData(latitude, longitude);
      }
    }
  };
  
  xhr.open('GET', url, true);
  xhr.timeout = 10000;
  xhr.ontimeout = function() {
    console.log('Reverse geocoding request timed out');
    weatherData.location = 'GPS Loc';
    // Still get weather data even if reverse geocoding timed out
    getWeatherData(latitude, longitude);
  };
  xhr.onerror = function() {
    console.log('Reverse geocoding request network error');
    weatherData.location = 'GPS Loc';
    // Still get weather data even if reverse geocoding failed
    getWeatherData(latitude, longitude);
  };
  xhr.send();
}

// Open-Meteo returns sunrise/sunset in the local time of the location, without
// an offset. Convert to a real point in time, so that it is also correct for a
// fixed city in another time zone.
function parseLocationTime(str, utcOffsetSeconds) {
  return new Date(Date.parse(str + ':00Z') - utcOffsetSeconds * 1000);
}

// WMO weather codes of drizzle, rain, showers and thunderstorms (not snow)
function isRain(code) {
  return (code >= 51 && code <= 67) || (code >= 80 && code <= 82) || code >= 95;
}

// Start and end of the next (or current) rain in seconds since 1970, both 0 if
// there is none in the forecast. An hour counts as rain if its weather code says
// so and the chance is at least 50% (or unknown). A dry break of one hour
// doesn't end it.
function findRain(response) {
  var rain = { start: 0, end: 0 };
  var chances = response.hourly.precipitation_probability || [];
  var now = Date.now() / 1000;
  for (var i = 0; i < response.hourly.time.length; i++) {
    // The forecast describes the hour before its time stamp
    var end = parseLocationTime(response.hourly.time[i], response.utc_offset_seconds || 0) / 1000;
    var start = end - 3600;
    if (end <= now) continue;

    var likely = chances[i] == null || chances[i] >= 50;
    var wet = isRain(response.hourly.weather_code[i]) && likely;
    if (start <= now && isRain(response.current_weather.weathercode)) wet = true;
    if (wet) {
      if (!rain.start) rain.start = start;
      rain.end = end;
    } else if (rain.start && start > rain.end) {
      break;
    }
  }
  return rain;
}

// Function to get weather data from Open-Meteo API
function getWeatherData(latitude, longitude) {
  // Request sunrise and sunset for today, along with current weather and hourly
  // forecast for 3 days (today, +1d, +2d). Let the API decide what "today" is:
  // the UTC date is already tomorrow during the evening in the Americas.
  var url = 'https://api.open-meteo.com/v1/forecast?latitude=' +
            latitude + '&longitude=' + longitude +
            '&current_weather=true&temperature_unit=' + config.temperatureUnit + '&windspeed_unit=kmh' +
            '&hourly=temperature_2m,weather_code,precipitation_probability' +
            '&daily=sunrise,sunset,weather_code,temperature_2m_max&timezone=auto&forecast_days=3';

  console.log('Fetching weather from: ' + url);

  var xhr = new XMLHttpRequest();
  xhr.onreadystatechange = function() {
    if (xhr.readyState === 4) {
      console.log('Weather request completed with status: ' + xhr.status);
      if (xhr.status === 200) {
        try {
          var response = JSON.parse(xhr.responseText);
          console.log('Weather response: ' + xhr.responseText);

          if (response.current_weather && response.current_weather.temperature !== undefined) {
            var temp = Math.round(response.current_weather.temperature);
            weatherData.temperature = temp.toString();
            weatherData.condition = response.current_weather.weathercode || 0;

            // Default to is_day from API if available, else calculate
            var isDay = true; // Default to true
            // Fallback: calculate from sunrise/sunset
            try {
              var sunrise = null, sunset = null;
              if (response.daily && response.daily.sunrise && response.daily.sunset) {
                var utcOffset = response.utc_offset_seconds || 0;
                sunrise = parseLocationTime(response.daily.sunrise[0], utcOffset);
                sunset = parseLocationTime(response.daily.sunset[0], utcOffset);
                var nowLocal = new Date();
                isDay = (nowLocal >= sunrise && nowLocal < sunset);
                // The watch switches day/night by itself at these times. During
                // polar night sunrise == sunset, during polar day it's 24h.
                var daylight = Math.round((sunset - sunrise) / 60000);
                if (daylight >= 0 && daylight <= 1440) {
                  weatherData.sunriseMinute = sunrise.getHours() * 60 + sunrise.getMinutes();
                  weatherData.daylightMinutes = daylight;
                }
              }
            } catch (e) {
              isDay = true; // Fallback to true if error
              console.log('Error calculating is_day: ' + e.message);
            }
            
            weatherData.is_day = isDay;

            // Extract forecast: now (current), tomorrow (daily), day after (daily)
            try {
              if (response.hourly && response.hourly.time && response.hourly.temperature_2m && response.hourly.weather_code) {
                // Slot 0: Current weather (now)
                weatherData.forecast[0].temp = Math.round(response.current_weather.temperature);
                weatherData.forecast[0].condition = response.current_weather.weathercode || 0;

                // Slots 1 & 2: Tomorrow and day after from daily forecast
                if (response.daily && response.daily.weather_code && response.daily.temperature_2m_max) {
                  // daily arrays: index 0 = today, 1 = tomorrow, 2 = day after
                  for (var di = 1; di <= 2; di++) {
                    if (di < response.daily.weather_code.length) {
                      weatherData.forecast[di].temp = Math.round(response.daily.temperature_2m_max[di]);
                      weatherData.forecast[di].condition = response.daily.weather_code[di];
                    }
                  }
                }

                console.log('Forecast: now=' + weatherData.forecast[0].temp + '/' + weatherData.forecast[0].condition +
                            ' +1d=' + weatherData.forecast[1].temp + '/' + weatherData.forecast[1].condition +
                            ' +2d=' + weatherData.forecast[2].temp + '/' + weatherData.forecast[2].condition);

                weatherData.rain = findRain(response);
                console.log('Rain: ' + weatherData.rain.start + ' - ' + weatherData.rain.end);

                // Extract 24 hours of today's data for the bottom bar graph (hours
                // 0-23). The hourly data starts at today's midnight.
                var hourlyTemps = [];
                var hourlyPrecip = [];
                for (var h = 0; h < 24; h++) {
                  hourlyTemps.push(Math.round(response.hourly.temperature_2m[h]));
                  var precip = (response.hourly.precipitation_probability && response.hourly.precipitation_probability[h]) || 0;
                  hourlyPrecip.push(Math.round(precip));
                }
                weatherData.hourlyTemps = hourlyTemps.join(',');
                weatherData.hourlyPrecip = hourlyPrecip.join(',');
                console.log('Hourly temps: ' + weatherData.hourlyTemps);
                console.log('Hourly precip: ' + weatherData.hourlyPrecip);
              }
            } catch (fe) {
              console.log('Forecast parse error: ' + fe.message);
            }

            console.log('Temperature: ' + weatherData.temperature + ', Weather code: ' + weatherData.condition + ', is_day: ' + isDay);
            localStorage.setItem('WEATHER_LAST_UPDATE', Date.now());
            sendDataToPebble();
          } else {
            console.log('Invalid weather response format - no current_weather');
            sendWeatherError('No Weather');
          }
        } catch (e) {
          console.log('Weather JSON parse error: ' + e.message);
          sendWeatherError('Weather Error');
        }
      } else {
        console.log('Weather request failed with status: ' + xhr.status + ', response: ' + xhr.responseText);
        sendWeatherError('Weather Error');
      }
    }
  };

  xhr.open('GET', url, true);
  xhr.timeout = 15000;
  xhr.ontimeout = function() {
    console.log('Weather request timed out');
    sendWeatherError('Timeout');
  };
  xhr.onerror = function() {
    console.log('Weather request network error');
    sendWeatherError('Net Error');
  };
  xhr.send();
}


// Fetch the user-configured URL, extract the two lines with the user's
// regexes and send them to the watch.
function extractLine(text, pattern) {
  var m = (text || '').match(pattern);
  if (!m) {
    return null;
  }
  // Prefer the first capture group, fall back to the whole match
  var value = (m.length > 1 && m[1] !== undefined) ? m[1] : m[0];
  return value.trim().substring(0, 32);
}

function fetchCustomUrl() {
  if (!config.customUrl || config.customUrl.trim() === '') {
    console.log('No custom URL configured, skipping fetch');
    return;
  }

  var url = config.customUrl.trim();

  if (!/^(https?|ftp):\/\//i.test(url)) {
    console.log('Custom URL must be a valid URL, skipping: ' + url);
    enqueueMessage('custom_data', { 'CUSTOM_DATA_ERROR': 1 });
    return;
  }

  console.log('Fetching custom URL: ' + url);

  var re1 = null;
  var re2 = null;
  try {
    if (config.customRegexLine1) re1 = new RegExp(config.customRegexLine1);
    if (config.customRegexLine2) re2 = new RegExp(config.customRegexLine2);
  } catch (err) {
    console.log('Invalid custom regex, skipping fetch: ' + err.message);
    enqueueMessage('custom_data', { 'CUSTOM_DATA_ERROR': 1 });
    return;
  }

  var xhr = new XMLHttpRequest();
  xhr.onreadystatechange = function() {
    if (xhr.readyState === 4) {
      if (xhr.status === 200) {
        localStorage.setItem('CUSTOM_LAST_UPDATE', Date.now());
        var text = (xhr.responseText || '').trim();
        var line1 = re1 ? extractLine(text, re1) : text.substring(0, 32);
        var line2 = re2 ? extractLine(text, re2) : '';
        // Only send a line 2 if a line 1 exists, so the watch never shows
        // an orphaned second line or wipes a working single-line value.
        if (line1 === null || line1 === '') {
          console.log('Line 1 is empty, keeping last known value');
          return;
        }
        if (line2 === null) line2 = '';
        console.log('Custom lines: [' + line1 + '] | [' + line2 + ']');
        enqueueMessage('custom_data', { 'CUSTOM_LINE_1': line1, 'CUSTOM_LINE_2': line2 },
          function() { localStorage.removeItem('CUSTOM_LAST_UPDATE'); });
      } else {
        // Transient failure - keep showing the last known-good value on the watch
        // instead of overwriting it (same approach as weather).
        console.log('Custom URL request failed with status: ' + xhr.status + ', keeping last known value');
      }
    }
  };

  xhr.open('GET', url, true);
  xhr.timeout = 10000;
  xhr.ontimeout = function() {
    console.log('Custom URL request timed out, keeping last known value');
  };
  xhr.onerror = function() {
    console.log('Custom URL request network error, keeping last known value');
  };
  xhr.send();
}


function colorThemeStrToInt(themeStr) {
  if (themeStr === 'light') {
    return 1;
  } else if (themeStr === 'dynamic') {
    return 2;
  } else if (themeStr === 'quiet') {
    return 3;
  } else {
    return 0; // Default to dark
  }
}


// Message queue - Pebble can only handle one AppMessage in-flight at a time
var messageQueue = [];
var isSending = false;

function sendNextInQueue() {
  if (messageQueue.length === 0) {
    isSending = false;
    return;
  }

  isSending = true;
  var entry = messageQueue.shift();
  console.log('Sending message: ' + entry.label);

  Pebble.sendAppMessage(entry.message,
    function() {
      console.log('Sent successfully: ' + entry.label);
      sendNextInQueue();
    },
    function(e) {
      console.log('Failed to send ' + entry.label + ': ' + JSON.stringify(e));
      // Retry once after a short delay
      if (!entry.retried) {
        entry.retried = true;
        messageQueue.unshift(entry);
        setTimeout(sendNextInQueue, 200);
      } else {
        console.log('Giving up on: ' + entry.label);
        if (entry.onGiveUp) entry.onGiveUp();
        sendNextInQueue();
      }
    }
  );
}

// onGiveUp (optional) runs when the message could not be delivered
function enqueueMessage(label, message, onGiveUp) {
  messageQueue.push({ label: label, message: message, retried: false, onGiveUp: onGiveUp });
  if (!isSending) {
    sendNextInQueue();
  }
}

// Sends the settings (all small integers)
function sendConfigToPebble() {
  console.log('Queueing config for pebble.');

  enqueueMessage('config', {
    'COLOR_THEME': colorThemeStrToInt(config.colorTheme),
    'STEP_GOAL': config.stepGoal,
    'TEMPERATURE_UNIT': config.temperatureUnit === 'fahrenheit' ? 1 : 0,
    'ENABLE_ANIMATIONS': config.enableAnimations ? 1 : 0,
    'ENABLE_MESH': config.enableMesh ? 1 : 0,
    'LAYOUT_UPPER_LEFT': config.layoutUpperLeft,
    'LAYOUT_UPPER_RIGHT': config.layoutUpperRight,
    'LAYOUT_LOWER_LEFT': config.layoutLowerLeft,
    'LAYOUT_LOWER_RIGHT': config.layoutLowerRight,
    'DISCONNECT_POSITION': config.disconnectPosition,
    'WEATHER_FORECAST_DURATION': config.forecastDuration,
    'WEATHER_FORECAST_FLICK_MODE': config.forecastFlickMode,
    'DATE_FORMAT': config.dateFormat,
    'LIGHT_BOX_COLOR_ENUM': bgColorToWatch(config.lightBoxColor),
    'DARK_BOX_COLOR_ENUM': bgColorToWatch(config.darkBoxColor),
    'DARK_SHOW_BORDER': config.darkShowBorder ? 1 : 0,
    'VIBRATE_ON_DISCONNECT': config.vibrateOnDisconnect ? 1 : 0,
    'LIGHT_BG_COLOR_ENUM': bgColorToWatch(config.lightBgColor),
    'DARK_BG_COLOR_ENUM': bgColorToWatch(config.darkBgColor),
    'LEADING_ZERO': config.leadingZero ? 1 : 0,
    'SHOW_QUIET_TIME': config.showQuietTime ? 1 : 0,
    'NEXT_ALARM': Number(config.nextAlarm),
    'RAIN_LINE': config.rainLine ? 1 : 0,
    'STEP_RING': config.stepRing ? 1 : 0,
    'CALM_QUIET_TIME': config.calmQuietTime ? 1 : 0,
    'TRANSLATE_DATE': config.translateDate ? 1 : 0,
    'HOURLY_BUZZ': config.hourlyBuzz ? 1 : 0,
    'CUSTOM_REFRESH': config.customRefreshMinutes
  });
}

// Sends settings and weather in smaller chunks. Only call this with weather
// that was just fetched: the watch takes whatever arrives as live weather, so
// an old value (or the 'Error' of a failed request) would replace a good one.
function sendDataToPebble() {
  sendConfigToPebble();

  if (weatherData.location !== 'Loading...') {
    var weather = {
      'WEATHER_TEMPERATURE': weatherData.temperature,
      'WEATHER_LOCATION': weatherData.location,
      'WEATHER_CONDITION': weatherData.condition,
      'WEATHER_IS_DAY': weatherData.is_day ? 1 : 0,
      'FORECAST_TEMP_1': weatherData.forecast[0].temp,
      'FORECAST_TEMP_2': weatherData.forecast[1].temp,
      'FORECAST_TEMP_3': weatherData.forecast[2].temp,
      'FORECAST_CONDITION_1': weatherData.forecast[0].condition,
      'FORECAST_CONDITION_2': weatherData.forecast[1].condition,
      'FORECAST_CONDITION_3': weatherData.forecast[2].condition,
      'RAIN_START': weatherData.rain.start,
      'RAIN_END': weatherData.rain.end
    };
    if (weatherData.sunriseMinute !== null) {
      weather['SUNRISE_MINUTE'] = weatherData.sunriseMinute;
      weather['DAYLIGHT_MINUTES'] = weatherData.daylightMinutes;
    }
    // Not delivered: fetch again as soon as the watch is back
    enqueueMessage('weather', weather, function() { localStorage.removeItem('WEATHER_LAST_UPDATE'); });
    enqueueMessage('hourly', {
      'HOURLY_TEMPS': weatherData.hourlyTemps,
      'HOURLY_PRECIP': weatherData.hourlyPrecip
    });
  }
}

// Tells the watch why there is no weather. The watch only shows it as long as it
// never received any weather, so an error never replaces good data.
function sendWeatherError(text) {
  enqueueMessage('weather error', { 'WEATHER_ERROR': text });
}

// Event listeners from app
Pebble.addEventListener('appmessage', function(e) {
  console.log('AppMessage received: ' + JSON.stringify(e.payload));
  
  // Check if it's a weather update request
  if (e.payload.WEATHER_REQUEST) {
    console.log('Weather update requested from watch');
    fetchWeatherForLocation();
  }

  // Check if it's a custom URL update request
  if (e.payload.CUSTOM_URL_REQUEST) {
    if (isCustomDataNeeded()) {
      console.log('Custom URL update requested from watch');
      fetchCustomUrl();
    } else {
      console.log('Custom URL update requested but no custom data slot configured, skipping');
    }
  }
  
  // Check if it's a location configuration update
  if (e.payload.WEATHER_LOCATION_CONFIG) {
    config.location = e.payload.WEATHER_LOCATION_CONFIG;
    console.log('Location configuration updated to: ' + config.location);
    fetchWeatherForLocation();
  }
});


Pebble.addEventListener('webviewclosed', function(e) {
  if (e && !e.response) {
    return;
  }
  
  // Get the keys and values from Clay
  // Get the keys and values from each config item
  var dict = clay.getSettings(e.response, false);
  console.log('Configuration received: ' + JSON.stringify(dict));
  var layoutChanged = false;

  // Update all config values first before sending anything, since AppMessage
  // can only handle one in-flight message at a time.
  if (dict.DISCONNECT_POSITION) {
    config.disconnectPosition = parseInt(dict.DISCONNECT_POSITION.value);
    localStorage.setItem('DISCONNECT_POSITION', config.disconnectPosition);
    console.log('Disconnect position saved to: ' + config.disconnectPosition);
  }

  if (dict.WEATHER_LOCATION_CONFIG !== undefined) {
    config.location = dict.WEATHER_LOCATION_CONFIG.value || ''; // Empty string for GPS
    localStorage.setItem('WEATHER_LOCATION_CONFIG', config.location);
    console.log('Location saved to: "' + config.location + '" (empty = GPS)');
  }
  
  if (dict.COLOR_THEME) {
    config.colorTheme = dict.COLOR_THEME.value;
    localStorage.setItem('COLOR_THEME', config.colorTheme);
    console.log('Color theme saved to: ' + config.colorTheme);
    layoutChanged = true;
  }
  
  if (dict.STEP_GOAL) {
    config.stepGoal = parseInt(dict.STEP_GOAL.value) || 10000; // field left empty
    localStorage.setItem('STEP_GOAL', config.stepGoal);
    console.log('Step goal saved to: ' + config.stepGoal);
    layoutChanged = true;
  }
  
  if (dict.TEMPERATURE_UNIT) {
    config.temperatureUnit = dict.TEMPERATURE_UNIT.value;
    localStorage.setItem('TEMPERATURE_UNIT', config.temperatureUnit);
    console.log('Temperature unit saved to: ' + config.temperatureUnit);
  }

  if (dict.ENABLE_ANIMATIONS) {
    config.enableAnimations = dict.ENABLE_ANIMATIONS.value;
    localStorage.setItem('ENABLE_ANIMATIONS', config.enableAnimations);
    console.log('Enable animations saved to: ' + config.enableAnimations);
    layoutChanged = true;
  }

  if (dict.ENABLE_MESH) {
    config.enableMesh = dict.ENABLE_MESH.value;
    localStorage.setItem('ENABLE_MESH', config.enableMesh);
    console.log('Enable mesh saved to: ' + config.enableMesh);
    layoutChanged = true;
  }

  if (dict.LIGHT_BOX_COLOR_ENUM !== undefined && isValidBgColor(dict.LIGHT_BOX_COLOR_ENUM.value)) {
    config.lightBoxColor = dict.LIGHT_BOX_COLOR_ENUM.value;
    localStorage.setItem('LIGHT_BOX_COLOR_ENUM', config.lightBoxColor);
    layoutChanged = true;
  }
  if (dict.LIGHT_BOX_COLOR_RGB !== undefined) {
    config.lightBoxColor = pickedBgColor(dict.LIGHT_BOX_COLOR_RGB.value);
    localStorage.setItem('LIGHT_BOX_COLOR_ENUM', config.lightBoxColor);
    layoutChanged = true;
  }

  if (dict.DARK_BOX_COLOR_ENUM !== undefined && isValidBgColor(dict.DARK_BOX_COLOR_ENUM.value)) {
    config.darkBoxColor = dict.DARK_BOX_COLOR_ENUM.value;
    localStorage.setItem('DARK_BOX_COLOR_ENUM', config.darkBoxColor);
    layoutChanged = true;
  }
  if (dict.DARK_BOX_COLOR_RGB !== undefined) {
    config.darkBoxColor = pickedBgColor(dict.DARK_BOX_COLOR_RGB.value);
    localStorage.setItem('DARK_BOX_COLOR_ENUM', config.darkBoxColor);
    layoutChanged = true;
  }

  if (dict.DARK_SHOW_BORDER) {
    config.darkShowBorder = dict.DARK_SHOW_BORDER.value;
    localStorage.setItem('DARK_SHOW_BORDER', config.darkShowBorder);
    console.log('Dark show border saved to: ' + config.darkShowBorder);
    layoutChanged = true;
  }

  if (dict.LIGHT_BG_COLOR_ENUM !== undefined && isValidBgColor(dict.LIGHT_BG_COLOR_ENUM.value)) {
    config.lightBgColor = dict.LIGHT_BG_COLOR_ENUM.value;
    localStorage.setItem('LIGHT_BG_COLOR_ENUM', config.lightBgColor);
    console.log('Light background color saved to: ' + config.lightBgColor);
    layoutChanged = true;
  }

  if (dict.DARK_BG_COLOR_ENUM !== undefined && isValidBgColor(dict.DARK_BG_COLOR_ENUM.value)) {
    config.darkBgColor = dict.DARK_BG_COLOR_ENUM.value;
    localStorage.setItem('DARK_BG_COLOR_ENUM', config.darkBgColor);
    console.log('Dark background color saved to: ' + config.darkBgColor);
    layoutChanged = true;
  }

  // Color watches show a color picker instead of the named colors
  if (dict.LIGHT_BG_COLOR_RGB !== undefined) {
    config.lightBgColor = pickedBgColor(dict.LIGHT_BG_COLOR_RGB.value);
    localStorage.setItem('LIGHT_BG_COLOR_ENUM', config.lightBgColor);
    console.log('Light background color saved to: ' + config.lightBgColor);
    layoutChanged = true;
  }

  if (dict.DARK_BG_COLOR_RGB !== undefined) {
    config.darkBgColor = pickedBgColor(dict.DARK_BG_COLOR_RGB.value);
    localStorage.setItem('DARK_BG_COLOR_ENUM', config.darkBgColor);
    console.log('Dark background color saved to: ' + config.darkBgColor);
    layoutChanged = true;
  }

  if (dict.LEADING_ZERO !== undefined) {
    config.leadingZero = dict.LEADING_ZERO.value;
    localStorage.setItem('LEADING_ZERO', config.leadingZero);
    console.log('Leading zero saved to: ' + config.leadingZero);
    layoutChanged = true;
  }

  if (dict.SHOW_QUIET_TIME !== undefined) {
    config.showQuietTime = dict.SHOW_QUIET_TIME.value;
    localStorage.setItem('SHOW_QUIET_TIME', config.showQuietTime);
    console.log('Show quiet time saved to: ' + config.showQuietTime);
    layoutChanged = true;
  }

  if (dict.NEXT_ALARM !== undefined) {
    config.nextAlarm = dict.NEXT_ALARM.value;
    localStorage.setItem('NEXT_ALARM', config.nextAlarm);
    console.log('Next alarm saved to: ' + config.nextAlarm);
    layoutChanged = true;
  }

  if (dict.RAIN_LINE !== undefined) {
    config.rainLine = dict.RAIN_LINE.value;
    localStorage.setItem('RAIN_LINE', config.rainLine);
    console.log('Rain line saved to: ' + config.rainLine);
    layoutChanged = true;
  }

  if (dict.STEP_RING !== undefined) {
    config.stepRing = dict.STEP_RING.value;
    localStorage.setItem('STEP_RING', config.stepRing);
    console.log('Step ring saved to: ' + config.stepRing);
    layoutChanged = true;
  }

  if (dict.CALM_QUIET_TIME !== undefined) {
    config.calmQuietTime = dict.CALM_QUIET_TIME.value;
    localStorage.setItem('CALM_QUIET_TIME', config.calmQuietTime);
    console.log('Calm quiet time saved to: ' + config.calmQuietTime);
    layoutChanged = true;
  }

  if (dict.TRANSLATE_DATE !== undefined) {
    config.translateDate = dict.TRANSLATE_DATE.value;
    localStorage.setItem('TRANSLATE_DATE', config.translateDate);
    console.log('Translate date saved to: ' + config.translateDate);
    layoutChanged = true;
  }

  if (dict.HOURLY_BUZZ !== undefined) {
    config.hourlyBuzz = dict.HOURLY_BUZZ.value;
    localStorage.setItem('HOURLY_BUZZ', config.hourlyBuzz);
    console.log('Hourly buzz saved to: ' + config.hourlyBuzz);
    layoutChanged = true;
  }

  if (dict.VIBRATE_ON_DISCONNECT !== undefined) {
    config.vibrateOnDisconnect = dict.VIBRATE_ON_DISCONNECT.value;
    localStorage.setItem('VIBRATE_ON_DISCONNECT', config.vibrateOnDisconnect);
    console.log('Vibrate on disconnect saved to: ' + config.vibrateOnDisconnect);
    layoutChanged = true;
  }

  var customUrlChanged = false;
  if (dict.CUSTOM_URL !== undefined) {
    config.customUrl = dict.CUSTOM_URL.value || '';
    localStorage.setItem('CUSTOM_URL', config.customUrl);
    console.log('Custom URL saved to: ' + config.customUrl);
    customUrlChanged = true;
  }
  if (dict.CUSTOM_REGEX_1 !== undefined) {
    config.customRegexLine1 = dict.CUSTOM_REGEX_1.value || '';
    localStorage.setItem('CUSTOM_REGEX_1', config.customRegexLine1);
    console.log('Custom line 1 regex saved to: ' + config.customRegexLine1);
    customUrlChanged = true;
  }
  if (dict.CUSTOM_REGEX_2 !== undefined) {
    config.customRegexLine2 = dict.CUSTOM_REGEX_2.value || '';
    localStorage.setItem('CUSTOM_REGEX_2', config.customRegexLine2);
    console.log('Custom line 2 regex saved to: ' + config.customRegexLine2);
    customUrlChanged = true;
  }
  if (customUrlChanged && isCustomDataNeeded()) {
    fetchCustomUrl();
  }

  // After the URL, so a changed refresh never fetches the old URL
  if (dict.CUSTOM_REFRESH) {
    var refresh = parseInt(dict.CUSTOM_REFRESH.value) || 30;
    if (refresh !== config.customRefreshMinutes) {
      config.customRefreshMinutes = refresh;
      localStorage.setItem('CUSTOM_REFRESH', refresh);
      console.log('Custom data refresh saved to: ' + refresh + ' min');
      startCustomUpdate(); // the next fetch follows the new interval
      layoutChanged = true;
    }
  }

  if (dict.DATE_FORMAT !== undefined) {
    config.dateFormat = dict.DATE_FORMAT.value || ' %a %d';
    localStorage.setItem('DATE_FORMAT', config.dateFormat);
    console.log('Date format saved to: ' + config.dateFormat);
    layoutChanged = true;
  }

  if (dict.WEATHER_FORECAST_DURATION) {
    config.forecastDuration = parseInt(dict.WEATHER_FORECAST_DURATION.value);
    localStorage.setItem('WEATHER_FORECAST_DURATION', config.forecastDuration);
    console.log('Forecast duration saved to: ' + config.forecastDuration);
    layoutChanged = true;
  }

  if (dict.WEATHER_FORECAST_FLICK_MODE) {
    config.forecastFlickMode = parseInt(dict.WEATHER_FORECAST_FLICK_MODE.value);
    localStorage.setItem('WEATHER_FORECAST_FLICK_MODE', config.forecastFlickMode);
    console.log('Forecast flick mode saved to: ' + config.forecastFlickMode);
    layoutChanged = true;
  }

  // A corner is either a built-in complication (its InfoType number) or a
  // plugin value (encoded spec, see plugins.js) which the watch shows as
  // INFO_TYPE_PLUGIN.
  var layoutFields = [
    { key: 'LAYOUT_UPPER_LEFT', field: 'layoutUpperLeft' },
    { key: 'LAYOUT_UPPER_RIGHT', field: 'layoutUpperRight' },
    { key: 'LAYOUT_LOWER_LEFT', field: 'layoutLowerLeft' },
    { key: 'LAYOUT_LOWER_RIGHT', field: 'layoutLowerRight' }
  ];
  layoutFields.forEach(function(entry, slot) {
    if (!dict[entry.key]) return;
    var value = dict[entry.key].value;
    var type = plugins.isPluginValue(value) ? plugins.INFO_TYPE_PLUGIN : parseInt(value);
    if (isNaN(type)) return;
    plugins.saveSpec(slot, value);
    config[entry.field] = type;
    localStorage.setItem(entry.key, type);
    layoutChanged = true;
  });
  if (layoutChanged) {
    console.log('Layout saved: ' + config.layoutUpperLeft + ',' + config.layoutUpperRight + ',' + config.layoutLowerLeft + ',' + config.layoutLowerRight);
    sendConfigToPebble();
    startPlugins();
  }
  fetchWeatherForLocation(); // once, with the new location and unit
});

// Subscribe the corners that show plugin values. Plugins push their own
// updates, so they don't need the periodic update.
function startPlugins() {
  plugins.start([
    config.layoutUpperLeft,
    config.layoutUpperRight,
    config.layoutLowerLeft,
    config.layoutLowerRight
  ], enqueueMessage);
}

// Update weather and custom data every 30 minutes, each counted from when it was
// last received (timestamp in localStorage). The phone app restarts this script
// whenever the watch reconnects: a timer that starts over each time would let
// the data get far older than that, or never update it on a shaky connection.
var UPDATE_INTERVAL_MS = 30 * 60 * 1000;
var periodicTimers = {};

function startPeriodicUpdate(timestampKey, update, intervalMs) {
  var interval = intervalMs || UPDATE_INTERVAL_MS;
  clearTimeout(periodicTimers[timestampKey]);
  var lastUpdate = Number(localStorage.getItem(timestampKey)) || 0;
  var wait = lastUpdate + interval - Date.now();
  if (wait <= 0 || wait > interval) { // due, or the clock was changed
    console.log('Periodic update: ' + timestampKey);
    update();
    wait = interval;
  }
  periodicTimers[timestampKey] = setTimeout(function() {
    startPeriodicUpdate(timestampKey, update, intervalMs);
  }, wait);
}

// Custom data has its own interval (Refresh setting)
function startCustomUpdate() {
  startPeriodicUpdate('CUSTOM_LAST_UPDATE', function() {
    if (isCustomDataNeeded()) fetchCustomUrl();
  }, config.customRefreshMinutes * 60 * 1000);
}


// Handle Pebble ready event
Pebble.addEventListener('ready', function() {
  console.log('PebbleKit JS ready!');
  // Push layout/config to watch immediately so panels are correct before data arrives
  sendConfigToPebble();
  startPlugins();
  // A bit later, as a watchface that just started asks for the weather itself
  setTimeout(function() {
    startPeriodicUpdate('WEATHER_LAST_UPDATE', fetchWeatherForLocation);
    startCustomUpdate();
  }, 10 * 1000);
});


// Handle configuration page request
Pebble.addEventListener('showConfiguration', function() {
  console.log('Showing configuration page');
  // Offer the installed plugins' values as corner choices (no-op on phone
  // apps without plugin support).
  clay.config = plugins.extendClayConfig(clayConfig);
  // Start the color pickers at the colors in use (also those chosen by name in
  // an older version)
  var colors = {
    'LIGHT_BG_COLOR_RGB': bgColorToRgb(config.lightBgColor),
    'DARK_BG_COLOR_RGB': bgColorToRgb(config.darkBgColor),
    'LIGHT_BOX_COLOR_RGB': bgColorToRgb(config.lightBoxColor),
    'DARK_BOX_COLOR_RGB': bgColorToRgb(config.darkBoxColor)
  };
  // The lists of black-and-white watches only know the names
  if (isValidBgColor(config.lightBoxColor)) colors['LIGHT_BOX_COLOR_ENUM'] = config.lightBoxColor;
  if (isValidBgColor(config.darkBoxColor)) colors['DARK_BOX_COLOR_ENUM'] = config.darkBoxColor;
  clay.setSettings(colors);
  Pebble.openURL(clay.generateUrl());
});
