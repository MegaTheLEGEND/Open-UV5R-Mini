// What the site says about each app: the build switch it goes by, the name the radio shows, a picture and a line or two.
// An app of a newer version that is missing here still shows, with its switch's help text. id: src/module/modules.def.

export const APPS = [
  { id: 0, sw: 'ENABLE_APP_FM', name: 'FM RADIO', title: 'FM radio', cat: 'Listen', img: 'app_fm_rds', builtin: true,
    text: 'Broadcast radio from 64 to 108 MHz with presets and RDS. It is part of the system, so it can be left out of a build but not added or removed later.' },
  { id: 1, sw: 'ENABLE_APP_WEATHER', name: 'WEATHER', title: 'Weather', cat: 'Listen', img: 'app_weather',
    text: 'The NOAA and Canadian weather channels. It finds the strongest one when you open it.' },
  { id: 2, sw: 'ENABLE_APP_HEARD', name: 'HEARD', title: 'Heard', cat: 'Tools', img: 'app_heard',
    text: 'What you received last: where, for how long and how long ago. Pick one to go there.' },
  { id: 3, sw: 'ENABLE_APP_SPECTRUM', name: 'SPECTRUM', title: 'Spectrum', cat: 'Tools', img: 'app_spectrum',
    text: 'The band around your frequency as bars, with the peak marked.' },
  { id: 4, sw: 'ENABLE_APP_METER', name: 'SIGNAL METER', title: 'Signal meter', cat: 'Tools', img: 'app_meter',
    text: 'Level, S-units, peak and history for fox hunting, with a tick that speeds up.' },
  { id: 5, sw: 'ENABLE_APP_CHANNELS', name: 'CHANNELS', title: 'Channels', cat: 'Tools', img: 'app_channels',
    text: 'Your channel list with names. Scroll, pick, talk.' },
  { id: 6, sw: 'ENABLE_APP_APRS', name: 'APRS', title: 'APRS', cat: 'Digital', img: null, exp: true,
    text: 'Sends your position and lists the stations it hears.' },
  { id: 7, sw: 'ENABLE_APP_SUBGHZ', name: 'SUB-GHZ', title: 'Sub-GHz', cat: 'Digital', img: null, exp: true,
    text: 'Listens for 315 and 433 MHz remotes and reads their codes. Receive only.' },
  { id: 8, sw: 'ENABLE_APP_MORSE', name: 'MORSE', title: 'Morse', cat: 'Digital', img: 'app_morse',
    text: 'Reads Morse off the air, sends what you type, and gives you practice groups.' },
  { id: 9, sw: 'ENABLE_APP_BREAKOUT', name: 'BREAKOUT', title: 'Breakout', cat: 'Games', img: 'app_breakout',
    text: 'Bricks, a ball and a paddle.' },
  { id: 10, sw: 'ENABLE_APP_CWBEACON', name: 'CW BEACON', title: 'CW beacon', cat: 'Digital', img: 'app_cwbeacon',
    text: 'Sends a line of Morse once, or every 1 to 30 minutes.' },
  { id: 11, sw: 'ENABLE_APP_FCOPY', name: 'FREQ COPY', title: 'Frequency copy', cat: 'Tools', img: 'app_fcopy',
    text: 'Hold a transmitting radio nearby and it finds the frequency and tone, then saves both.' },
  { id: 12, sw: 'ENABLE_APP_SNAKE', name: 'SNAKE', title: 'Snake', cat: 'Games', img: 'app_snake',
    text: 'Eat, grow, don\'t bite yourself.' },
  { id: 13, sw: 'ENABLE_APP_BTSCAN', name: 'BLE SCAN', title: 'BLE scan', cat: 'Bluetooth', img: null, exp: true, bt: true,
    text: 'Bluetooth LE devices around you, strongest first.' },
  { id: 14, sw: 'ENABLE_APP_BTBEACON', name: 'BT BEACON', title: 'BT beacon', cat: 'Bluetooth', img: null, exp: true, bt: true,
    text: 'Makes the radio a beacon: its name, an iBeacon or a web address.' },
  { id: 15, sw: 'ENABLE_APP_BTSERIAL', name: 'BT SERIAL', title: 'BT serial', cat: 'Bluetooth', img: null, exp: true, bt: true,
    text: 'A terminal over Bluetooth. Remote control and updates over Bluetooth need this one.' },
  { id: 16, sw: 'ENABLE_APP_BTCHIRP', name: 'BT CHIRP', title: 'BT CHIRP', cat: 'Bluetooth', img: null, exp: true, bt: true,
    text: 'Program the radio with CHIRP without the cable.' },
  { id: 17, sw: 'ENABLE_APP_BTINFO', name: 'BT INFO', title: 'BT info', cat: 'Bluetooth', img: null, exp: true, bt: true,
    text: 'The radio\'s Bluetooth address and what the chip can do.' },
  { id: 18, sw: 'ENABLE_APP_SYSINFO', name: 'SYSTEM INFO', title: 'System info', cat: 'Tools', img: 'app_sysinfo',
    text: 'Battery, calibration, flash, channels and uptime. Opens from ABOUT with 1.' },
];
export const SECTORS = 25;               // 4 KB each: the room for apps (src/module/map.h)

const bySw = new Map(APPS.map(a => [a.sw, a])), byId = new Map(APPS.map(a => [a.id, a]));
export const appBySwitch = sw => bySw.get(sw) || null;
export const appById = id => byId.get(id) || null;

// a version's modules, from its src/module/modules.mk: {switch: {id, sectors}}
export function modulesOfVersion(files) {
  const out = {}, t = files['src/module/modules.mk'];
  if (!t) return out;
  let sw = null;
  for (const l of t.replace(/\r/g, '').split('\n')) {
    const a = /^ifneq \(\$\((ENABLE_\w+)\),0\)/.exec(l), b = /APP_SECTORS=(\d+).*APP_ID=(\d+)/.exec(l);
    if (a) sw = a[1];
    if (b && sw) { out[sw] = { id: +b[2], sectors: +b[1] }; sw = null; }
  }
  return out;
}

// an app's picture, or a tile with its first letters (the radio's own screen colours)
export function appPicture(a) {
  if (a.img) {
    const i = document.createElement('img');
    i.src = `img/${a.img}.png`; i.width = i.height = 96; i.alt = ''; i.loading = 'lazy';
    i.className = 'app-pic';
    return i;
  }
  const d = document.createElement('div');
  d.className = 'app-pic app-tile'; d.textContent = a.title.replace(/^(BT|BLE) /, '').slice(0, 4).toUpperCase(); d.setAttribute('aria-hidden', 'true');
  return d;
}
