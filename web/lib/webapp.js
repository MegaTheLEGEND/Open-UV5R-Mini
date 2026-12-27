// Web pages of apps (docs/WEB-APPS.md): what the page and an app's own page may say to each other. The app's page runs
// in a locked frame and can only talk to its own app on the radio.

// the name of the app open on the radio, from !state ('' none). The radio writes spaces as '_'.
export const openApp = lines => (/(?:^| )screen APP app (\S+)/.exec(lines.join(' ')) || [])[1] || '';

export const radioName = name => name.replace(/ /g, '_');

// what an app's page may send to its app: one line of printable ASCII, short enough for the radio's line buffer.
// Never a command of its own: the page puts "app " in front.
export const sendable = text => typeof text === 'string' && text.length <= 180 && /^[\x20-\x7e]*$/.test(text);
