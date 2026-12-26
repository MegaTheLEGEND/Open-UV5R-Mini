# Apps with a web page

An app of the [apps repository](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps) can have a page of its own, shown on
the web page's Apps, Remote control and Radio pages while the app is open on the radio.

## Files

| File in the app's folder | What |
| --- | --- |
| `web/main.ts` | TypeScript, one file, no imports. Needed for a page |
| `web/index.html` | optional: the page's elements |
| `web/style.css` | optional |

The site build (`web/tools/mkwebapps.mjs`) removes the types and makes one file, `webapps/<folder>.html`. Types are not
checked, and TypeScript that needs more than removing types (`enum`, `namespace`) does not build. A page that does not
build is left out; the rest of the site is made as usual.

The page fills the browser window, with a **Full screen** button where the browser has one. The apps repository's DECK is
a fuller example: a radio front panel. WEB DEMO is the small test app used by `node tests/webapp_emu.mjs`.

## Talking to the radio

| In the page | On the radio (`app/monitor.h`) |
| --- | --- |
| `await radio.send('text')` gives the answer lines | `gMonApp = fn;` in `enter()`, 0 in `leave()`. `fn` answers with `MON_Line("@...")` and returns true, or false for an error |
| `radio.onMessage(text => ...)` | `MON_Event("msg", "text")` |

A line to the app is at most 180 printable ASCII characters.

## Opening

- The page looks at `!state` once a second (two over Bluetooth). When the radio's open app has a web page, it is shown;
  when the app is left, it goes.
- **Open** on an installed app's card sends `!open NAME`. This needs a system from this change or newer. An older system
  still shows the page when the app is opened on the radio. An app already open stays open; `!open` does nothing while the
  radio transmits, is in safe mode or is installing an update.
- The browser has to be connected already: the radio cannot start it.

## What a page can do

It runs in a frame with no access to the rest of the site, the cable or Bluetooth, and with no network
(`Content-Security-Policy`). The only way out is a line to its own app, while that app is open. It cannot send other
radio commands, so it cannot change settings or write flash.

A frame can still navigate itself to another address, so read a page's code before merging it.

Apps from other repositories (**Apps from other people**) do not get pages.

## Testing

`node tests/webapp_host.mjs` (the page build and the checks on what is sent), `node tests/webapp_emu.mjs` (the radio's
side with the apps repository's WEB DEMO, in the emulator; needs a built image).
