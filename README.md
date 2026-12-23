# Pebble Mesh

<p align="center">
  <img src="screenshots/banner.png" alt="Banner">
</p>

Pebble Mesh is an open-source, retro-digital watch face designed for maximum clarity and essential stats. This face features a signature dot-matrix grid background that gives it a crisp, monochrome, and classic aesthetic including a retro typewriter animation.

## FEATURES
- Bold Time Display: Large, easy-to-read
- Plugins: Not only some predefined complications, but also Pebbles plugin system
- Custom colors: Select custom colors for dark and light theme
- Configurable Infos: Weather, temperature + location, step count, battery level, date, heart rate, data fetched from a custom url or a value from any installed Pebble plugin (phone app 2.0+).
- Minute Animation: Watch for a subtle, satisfying line animation every time the minute changes!
- Detailed Weather Screen: Double flickr to open the detailed weather screen.
- Highly Customizable: Choose what info to show where and how to show it. Different themes, animations, and more.

## SETTINGS
- Theme: Light, Dark, Dynamic (sunrise / sunset), Dynamic (quiet time)
- Enable / Disable animations
- Location: Current or Fixed Name
- Temperature Unit: °C, °F
- Show Quiet Time: A small moon at the top while Quiet Time is on
- Next Alarm: The next alarm set on the watch, when it rings within 12 hours. Off, next to the date, or at the bottom (Pebble Round 2 only). Not available on Pebble Time and Pebble 2.
- Translate Date: Day and month names in the language of the watch
- Calm Quiet Time: Only the time, date and next alarm while Quiet Time is on. A flick brings everything back for a few seconds.
- Rain Line: "Rain at 4 PM" or "Rain until 6 PM" instead of the location when rain is near
- Step Ring: The outer ring fills with your steps and turns green at the step goal (Pebble Round 2)
- Hourly Buzz: A short tap at the start of every hour while Mesh is on screen. Skipped during Quiet Time.
- Custom Data Refresh: Load the custom URL every 30, 15 or 5 minutes
- Leading Zero: 07:30 or 7:30 (12-hour clock)
- Background Color: Any color of the watch, for the light and the dark theme (black, white or gray on black-and-white watches)
- Box Color: Color of the box behind the time, for the light and the dark theme. Select the background color to hide it
- Step Goal: 10k per default
- Layout: You can select what info to display where.

## PERMISSIONS & NETWORK ACCESS
The phone app asks you to approve what Pebble Mesh may access:
- open-meteo.com (required): Loads the weather and forecast, and finds the coordinates of a fixed city name.
- bigdatacloud.net (optional): Shows the name of the place you are in when the location is "Current" (GPS). Without it the weather still works and "GPS Loc" is shown instead. Not used with a fixed city.
- Location (optional): Your GPS position for the weather when the location is "Current". Not needed with a fixed city.
- Your custom URL (optional): Only if you use the "Custom Data" info. The phone app asks you to allow that site the first time it is loaded.
- Plugins shown in a corner load their data themselves, with the permissions you granted to each plugin.

## CONTRIBUTORS
- David Peer (https://github.com/peerdavid)
- koichirose (https://github.com/koichirose)
- Matt Richter (https://github.com/matthewmrichter)

## THANKS TO
- Weather provided by https://open-meteo.com/
- Reverse GeoCoding provided by https://bigdatacloud.net/
- Pebble Dev Iconography https://github.com/pebble-dev/iconography

## Donate
A "buy me a coffe" link is in the settings header :)

Or enter this link:
[![](https://www.paypalobjects.com/en_US/i/btn/btn_donateCC_LG.gif)](https://www.paypal.com/donate/?hosted_button_id=Y4PDJU84LC3N2)


Thank you so much!