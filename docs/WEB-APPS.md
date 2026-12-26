# Web pages for apps

An app of the [apps repository](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps) can have a page of its own. The web
page shows it over the whole window while that app is open on the radio. The page and the app talk in lines of text.

Pages are only made for apps in that repository. An app installed from another repository (**Apps from other people**)
has none.

## A small example

WEB DEMO, in the apps repository, is the whole of it.

On the radio, in the app's C file:

```c
#include "app/userapp.h"
#include "app/monitor.h"

static bool from_page(const char *args)   // a line from the page
{
    MON_Line("@got");                     // an answer line; it starts with @
    return true;                          // false: the page's send() fails
}

static void enter(void) { gMonApp = from_page; }
static void leave(void) { gMonApp = 0; }

static AppsResult_t key(KEY_Code_t k)
{
    if (k == KEY_ACT_MENU)
        MON_Event("msg", "Hello from the radio");   // to the page, unasked
    return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY;
}

static AppsResult_t tick(bool full)
{
    if (full)
        ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
    return APPS_STAY;
}

USER_APP("MY APP", enter, key, tick, leave, "MENU  SAY HELLO\nEXIT  LEAVE");
```

In `web/main.ts`:

```ts
declare const radio: {
  send(text: string): Promise<string[]>;
  onMessage(fn: (text: string) => void): void;
};

radio.onMessage(text => console.log(text));          // "Hello from the radio"
const lines = await radio.send('hello').catch(e => [e.message]);   // ["got"]
```

`main.ts` runs inside a function, so use `.then` or an `async` function where a top level `await` will not build.

## Files

| File in the app's folder | What |
| --- | --- |
| `web/main.ts` | TypeScript, one file, no imports. Needed for a page |
| `web/index.html` | optional: the page's elements. No `<html>` or `<head>` |
| `web/style.css` | optional |

The site build (`web/tools/mkwebapps.mjs`) removes the types and makes one file, `webapps/<folder>.html`. Types are not
checked. TypeScript that needs more than removing types (`enum`, `namespace`) does not build. A page that does not build
is left out, and the rest of the site is made as usual.

## The radio object

| Call | What it does |
| --- | --- |
| `radio.send(text)` | sends one line to the app and resolves with the app's answer lines, without their `@` |
| `radio.onMessage(fn)` | calls `fn(text)` for each `MON_Event("msg", text)` from the app. A second call replaces the first |

`send` rejects with an `Error` when:

| Why | Message |
| --- | --- |
| the line is over 180 characters or not printable ASCII | `one line of up to 180 plain characters` |
| the page is installing or updating | `the radio is busy` |
| the app has been left | `the app is not open on the radio` |
| the app returned false | `err` |
| no answer in 3 seconds | `no reply` |

## The radio's side

From `app/monitor.h`:

| Call | What it does |
| --- | --- |
| `gMonApp = fn` | `fn(const char *args)` gets the page's lines. Set it in `enter()`, set 0 in `leave()` |
| `MON_Line("@...")` | one answer line, from inside `fn`. A line without `@` is not passed on |
| `MON_Event("msg", "text")` | a message to the page at any time, about 190 characters at most |

One line is one message. To send more, send several lines. Over Bluetooth the link is slower than the cable, so send
small amounts and do not poll faster than a few times a second.

## Opening and closing

- The page asks the radio what is open once a second, or every two seconds over Bluetooth. The app's page appears when
  its app is open and goes when the app is left.
- **Open** on an installed app starts it on the radio. This needs a system newer than 1.0.26. An older system still shows
  the page when the app is opened on the radio. **Open** does nothing while the radio transmits, is in safe mode or is
  installing an update.
- **Close** hides the page until the app is left and opened again.
- The browser must be connected already. The radio cannot start the connection.

## What a page cannot do

The page runs in a locked frame. It has no network, no access to the rest of the site, the cable or Bluetooth, and no
storage in the browser (`localStorage` is not available). Its only way out is a line to its own app. It cannot send other
radio commands, so it cannot change settings or write flash.

A frame can still navigate itself to another address, so read a page's code before merging it.

## Testing

- `node web/tools/mkwebapps.mjs <apps folder> <output folder>` builds the pages (Node 22 or newer). It prints why a page
  was left out.
- `node tests/webapp_host.mjs` checks the build and what may be sent.
- `node tests/webapp_emu.mjs` runs WEB DEMO's radio side in the emulator. It needs a built image.
