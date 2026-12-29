retrocast in a browser
======================

Put this folder on any web server, or try it on this computer:

    python -m http.server 8000

in this folder, then open http://localhost:8000. Opened as a file
(double-clicked) the page cannot load its program.

For other devices, serve it over https: over plain http, Safari (every
iPhone and iPad) runs it about ten times slower, too slow to play.

On the first visit the page may load itself again once: sw.js then gives it
threads, where the server does not send the headers for them.

Games stay on the player's device. Saves, states, settings and BIOS files
are kept in the browser's storage: clearing the site's data deletes them.
A CD game is opened by picking its .cue and all its .bin files together, or
its .chd; the page reads the disc as the game asks for it, so it takes little memory.
This copy counts and sends nothing (only the project's own site counts visits).

retrocast is GPL-3.0 (LICENSE); its source: https://github.com/retrocast/retrocast
Tobu Tobu Girl (demo/) is by Tangram Games: code MIT (demo/LICENSE), art and
music CC BY 4.0, https://creativecommons.org/licenses/by/4.0/
