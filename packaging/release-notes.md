## What's new

### New

- `queenfisher --version` (or `-v`) prints the version without opening a window, also from a Windows terminal.
- AVI, FLAC, ALAC and OGG now show a size estimate too.
- Keeping Queenfisher in the tray is now a setting, off by default. With it on, closing the window also puts it in the tray, and Quit in the tray menu closes Queenfisher. With it off there's no tray icon, and minimize and close work as usual.

### Faster

- Starting Queenfisher no longer waits for yt-dlp's checksum or for the Library's files to be checked. Both run in the background.
- Long downloads with a lot of log output no longer slow down as the log grows.
- Stop during the final format check ends it right away instead of waiting for ffprobe.
- A change to one of ffmpeg's or Deno's files no longer makes Queenfisher check all of them again, only that one.

### Fixed

- A download that worked on its second try no longer shows the first try's error again.
- On videos with 5.1 sound, "Original audio" now names and sizes the track yt-dlp actually downloads, not a stereo one.
- A broken line from yt-dlp can no longer crash Queenfisher.
- File > Exit has the Ctrl+Q shortcut on Windows too.
- The AppImage now starts where libOpenGL isn't installed, such as a fresh Ubuntu desktop. Queenfisher never used it.
- The AppImage can download again on systems with a newer OpenSSL than its own (Ubuntu 26.04, Fedora 44 and others), where it failed with "TLS initialization failed" and couldn't fetch yt-dlp. It also uses the system's own list of trusted certificates now, so on Fedora connections no longer fail their certificate check.
- On a Mac, a server that refuses the connection is now reported right away instead of after the time limit (up to two minutes). The Mac apps now need macOS 13 or newer.
- AVI downloads no longer fail on videos with an odd width or height (Xvid can't encode those, so the last row or column is dropped).
- The final format check gives up after 5 minutes in total and lists any files it didn't get to.
- On Wayland, clicking the tray icon while the window was minimized hid it completely instead of bringing it back. Clicking it now always brings the window back unless it's already showing, also from another desktop.

### Security

- yt-dlp's signature is checked only against the pinned key; extra keys or subkeys in the key file are ignored.
- Video pictures are refused from every address that isn't public on the internet, including multicast, old site-local IPv6, 6to4, Teredo and NAT64 addresses that point at a local network. Redirects are no longer followed for the quick preview.
- The sign-in question shows a site with a non-Latin name in its plain ASCII form too, so a look-alike name can't pass for a real one.
- A link to a bare top-level domain no longer receives every cookie for that domain.
- ffmpeg and Deno must print their own version text, not just start, and they're unpacked from the very bytes that were checked, so swapping the download meanwhile changes nothing.
- Browser sign-ins: on Windows (and as root) the file every site's cookies pass through now exists only for a moment, not the whole time the browser is read. On Linux and macOS the folder they pass through can't be listed meanwhile, so other programs can't find them by name.
- Queenfisher's folders are created private (0700), and its record files readable only by you.
- On Linux, a second launch only talks to a running Queenfisher through a socket that belongs to you.
- Builds use stack protection, FORTIFY_SOURCE and full RELRO.
- On Windows, stopping a download no longer freezes the window while taskkill runs.
