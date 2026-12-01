<div align="center">
  <h1>Queenfisher</h1>
  <p>Free media downloader for Windows, macOS and Linux. Paste a link, pick a quality, done.</p>
  <a href="https://github.com/ArianARahimi/queenfisher/releases/latest/download/Queenfisher-Windows.exe"><img src="https://img.shields.io/badge/Download-Windows-1f6feb?logo=windows&logoColor=white&labelColor=333"></a>
  <a href="https://github.com/ArianARahimi/queenfisher/releases/latest/download/Queenfisher-macOS.zip"><img src="https://img.shields.io/badge/Download-macOS-1f6feb?logo=apple&logoColor=white&labelColor=333"></a>
  <a href="https://github.com/ArianARahimi/queenfisher/releases/latest/download/Queenfisher-macOS-Intel.zip"><img src="https://img.shields.io/badge/Download-macOS%20Intel-1f6feb?logo=apple&logoColor=white&labelColor=333"></a>
  <a href="https://github.com/ArianARahimi/queenfisher/releases/latest/download/Queenfisher-Linux.AppImage"><img src="https://img.shields.io/badge/Download-Linux-1f6feb?logo=linux&logoColor=white&labelColor=333"></a>
  <br>
  <a href="https://github.com/ArianARahimi/queenfisher/releases/latest"><img src="https://img.shields.io/github/v/release/ArianARahimi/queenfisher?label=Release&color=555&labelColor=333"></a>
  <a href="https://github.com/ArianARahimi/queenfisher/releases"><img src="https://img.shields.io/github/downloads/ArianARahimi/queenfisher/total?label=Downloads&color=555&labelColor=333"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/ArianARahimi/queenfisher?label=License&color=555&labelColor=333"></a>
</div>

![Queenfisher downloading a few videos, with a preview of the next one](docs/screenshots/download.png)

- Free and open source (GPLv3)
- No ads, no tracking, no account, nothing bundled. Once a day it asks GitHub for the newest version number (Settings can turn that off)
- Video as MP4, MKV, WebM, MOV, AVI, FLV or GIF; sound as MP3, WAV, FLAC, OGG, M4A, ALAC or the site's original

## How to use it

1. Copy a video link and click **Paste** (or press Ctrl+Shift+V). A preview shows the picture, the length, the qualities the video really has and roughly how big the file will be.
2. Pick a format and a quality on the left. Qualities the video doesn't have are greyed out.
3. Click **Download**. Add as many as you like; they download one after another, into your Downloads folder unless you pick another one with **Change...**.

Finished downloads stay in the **Library** tab, where you can search them, open them or show them in their folder.

`queenfisher --version` (or `-v`) prints the version without opening a window.

## Features

- YouTube previews appear almost at once; other sites take a few seconds.
- Remembers your format, quality, folder and extras between sessions.
- Extras: English subtitles, whole playlists, and skipping sponsor segments (SponsorBlock).
- Downloading the same video again asks whether to keep the file you have or overwrite it. Another quality is saved as its own file.
- Unfinished pieces stay out of your download folder, so only the finished file appears there.
- You only get the format you picked. Streams that can't become it aren't downloaded, and every finished file is checked with ffprobe: one that isn't the right container and codecs is deleted, and the download shows as failed.
- Can stay in the system tray (Settings > Keep Queenfisher in the tray), with download progress on hover. Off by default: minimize and close work as usual.

| Library | Sound formats |
| --- | --- |
| ![The Library tab with three finished downloads](docs/screenshots/library.png) | ![MP3 picked, with the quality options greyed out](docs/screenshots/audio.png) |

## Keeping yt-dlp working

Queenfisher keeps its own copy of yt-dlp and updates it for you.

- It downloads official yt-dlp releases from GitHub and only uses one after checking the yt-dlp developers' signature (key fingerprint `AC0C BBE6 848D 6A87 3464 AF4E 57CF 6593 3B5A 7581`) and the file's checksum.
- It checks for a new version once a day, between downloads.
- When a download fails in a way that usually means a site changed, it updates yt-dlp and tries again. If the newest release doesn't help, it asks whether to try yt-dlp's nightly build, which tends to get site fixes first, and goes back to the regular release once that catches up.
- The previous copy is kept, and a new one has to start and report its version before it replaces the old one.
- If a new yt-dlp breaks something, you can go back to the previous one by hand: close Queenfisher, then in its `bin` folder copy `yt-dlp.previous` over `yt-dlp` (`yt-dlp.exe.previous` over `yt-dlp.exe` on Windows). Queenfisher uses that copy and doesn't reinstall the version you left until a newer one comes out; **Check for yt-dlp Updates** installs the newest anyway. The `bin` folder is in `~/.local/share/Queenfisher/Queenfisher` on Linux, `%LOCALAPPDATA%\Queenfisher\Queenfisher` on Windows and `~/Library/Application Support/Queenfisher/Queenfisher` on macOS.
- A file put there that Queenfisher didn't check itself is never run; it fetches a checked copy instead. The same goes for the ffmpeg and Deno it fetches, which are checked again each time Queenfisher starts or their files change.
- It only ever runs its own checked copy, never a yt-dlp found elsewhere on the computer. Until that copy is in place, downloads wait.

## Download

Get the newest version from [Releases](https://github.com/ArianARahimi/queenfisher/releases).

- **Linux:** download `Queenfisher-<version>-x86_64.AppImage`, make it executable (`chmod +x`) and run it.
- **Windows:** download `Queenfisher-<version>-windows.exe` and run it. It's the whole program; nothing to install or unpack. The first time, Windows may say it protected your PC: click **More info**, then **Run anyway**.
- **macOS** (13 or newer): download the `-macos.zip` (Apple Silicon) or `-macos-intel.zip` (Intel), open it and open Queenfisher. The first time, macOS blocks it: System Settings → Privacy & Security → **Open Anyway**.

Each release's `SHA256SUMS` is signed with Queenfisher's release key, [`packaging/release-key.pub.pem`](packaging/release-key.pub.pem), which never leaves the maintainer's computer. To check a download, put it next to `SHA256SUMS`, `SHA256SUMS.sig` and the key, then run:

```
openssl pkeyutl -verify -rawin -pubin -inkey release-key.pub.pem -in SHA256SUMS -sigfile SHA256SUMS.sig
sha256sum -c --ignore-missing SHA256SUMS
```

Queenfisher itself only tells you about a new version when its signature checks out, so even someone who took over the GitHub account couldn't announce a fake one. To check that a download was built by this repository's GitHub Actions and not changed since, use the [GitHub CLI](https://cli.github.com/): `gh attestation verify <file> --repo ArianARahimi/queenfisher`.

Queenfisher uses [ffmpeg](https://ffmpeg.org/) to join video and sound and to convert between formats. On Windows it fetches yt-dlp's own build the first time (about 200 MB); on Linux and macOS, install ffmpeg yourself (on a Mac with [Homebrew](https://brew.sh/), or [MacPorts](https://www.macports.org/) on Intel Macs, which Homebrew no longer supports). YouTube also needs [Deno](https://deno.com/): one you have installed is used, otherwise Queenfisher fetches the official build (about 45 MB). Each Queenfisher release names one exact build of each and carries its SHA-256, so a file that differs in any way is refused. Newer builds come with Queenfisher updates.

## Privacy

Queenfisher sends nothing about you anywhere. No ads, no accounts, no tracking. It only connects to:

- the sites whose links you paste
- YouTube's picture and title service, for YouTube previews
- GitHub, to fetch and update yt-dlp, Deno (when it isn't installed) and ffmpeg on Windows
- GitHub, once a day, to see if there's a newer Queenfisher (Settings: **Check for new versions once a day**)
- SponsorBlock, only if you turn on skipping sponsor segments

Browser sign-in is off until you turn it on in Settings (**Use my browser's sign-in when a site asks for one**). Then, the first time a site asks you to sign in, Queenfisher asks whether to use your default browser's cookies for that site. yt-dlp gets that site's cookies only, in a private file deleted after the download, and they go only to that site.

Your history, settings and partial downloads stay on your computer, in your own user folders.

## Building

Needs Qt 6.5 or newer, OpenSSL 3, CMake and a C++20 compiler.

```
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/queenfisher
```

To build the Linux AppImage (into `dist/`):

```
./packaging/linux/appimage.sh
```

To build the Windows `.exe` on Linux (MinGW, host Qt 6.12; builds a static Qt the first time):

```
./packaging/windows/build-static.sh
```

## Releases

GitHub Actions builds every push to `main`, checks each file on VirusTotal and puts it on the
"Latest build" pre-release for testing. A commit titled `Release vX.Y.Z`, with the same version in
`CMakeLists.txt`, also drafts that release; `tools/sign-release.sh`, run right after the push,
waits for it, checks every file's attestation, signs `SHA256SUMS` and publishes it. The signing
key comes from `tools/make-release-key.sh`. Nothing VirusTotal flags gets as far as a draft. The check
needs a VirusTotal API key in the repository secret `VT_API_KEY`.

## Known issues

- Fetching yt-dlp has been tested on Linux, Windows and macOS; updating it on Linux and Windows. Going back to the previous yt-dlp by hand has been tested on Linux and Windows.
- Checking the fetched ffmpeg and Deno again, their version text, and unpacking them from the checked bytes have been tried on Windows 11; unpacking Deno that way also on Ubuntu 26.04 and macOS 26 (Intel). Stopping a download on Windows (taskkill, without waiting for it) has been tried on Windows 11. Starting Windows' taskkill by its full path has been tried on Windows 11, with a fake taskkill.exe next to Queenfisher. Keeping Queenfisher's folders private to the user has been tried on Linux and Windows (where your user folder already keeps other users out). The question about yt-dlp's nightly build, the check on thumbnail redirects, and leaving a site's own wording out when deciding to ask for a sign-in or a yt-dlp update have only been tested by automated tests so far. Copies fetched by an older Queenfisher are fetched once more, since they weren't noted file by file (tried on Windows).
- A video's picture is now fetched from the exact address Queenfisher checked, so a site can't swap in an address on your own network between the check and the download; redirects get the same treatment. Tried on Linux with pictures from YouTube, Wikimedia and GitHub (over IPv4 and IPv6); not yet on Windows or macOS.
- On Linux and macOS, ffmpeg must be installed; Queenfisher only fetches its own on Windows. On macOS it also looks in Homebrew's and MacPorts' folders, since apps opened from the Dock or Finder don't get the Terminal's search path. Tried with MacPorts' ffmpeg on an Intel Mac (macOS 26, in a virtual machine); not yet with Homebrew's on Apple Silicon.
- On Windows, Queenfisher fetches the static ffmpeg build (two programs, no DLLs). Windows Security blocked an unsigned DLL from the earlier shared build, which stopped downloads at the final format check. The static build, and checking the zip's checksum before unpacking it, have not been tried on Windows yet.
- On Fedora, the ffmpeg it ships (ffmpeg-free) can't open H.264 video until openh264 is installed (`sudo dnf install openh264`). Without it, MP4 downloads fail the final format check and are deleted.
- Fetching Queenfisher's own Deno has been tried on Windows, macOS (Intel) and Ubuntu 26.04 (on Linux it's used only when no Deno is installed).
- The Mac builds now use OpenSSL built from its pinned source instead of Homebrew's. Release builds no longer reuse the cached Windows Qt; that hasn't been through a release yet. A Windows release also takes its build tools only from Arch's archive of one day, never from Arch's current mirror (only test builds may fall back to it); also not through a release yet.
- Build attestations (`gh attestation verify`) are made for each latest build; 1.1.0 is the first release to get them.
- Signed releases start with 2.1.0; 2.0.0 and older don't check signatures. The signing script and the new-version notice's signature check have been tested with throwaway keys and automated tests, not yet through a real release.
- An installed ffmpeg older than 5.1 gets a note in the log and in the status bar, since newer ones fix bugs in reading media files. Tried on Linux, not yet on macOS. Putting back ffmpeg after an update stopped halfway has been tried on Windows 11.
- The Mac apps aren't signed by Apple. The Intel build has been tried on macOS 26 (in a virtual machine); the Apple Silicon build hasn't been tried yet.
- Browser sign-in is off until you turn it on in Settings. Then, the first time a site asks for a sign-in, Queenfisher asks whether to use your default browser's cookies for that site, and remembers the answer until sign-in is turned off. yt-dlp then gets that site's cookies only, never the browser's whole set. To pick them out, the browser's cookies pass through Queenfisher once: on Linux and macOS only through a pipe, never a file (tried on Linux with a real Waterfox sign-in; not yet on macOS). On Windows they pass through a file in Queenfisher's own folder, which exists only from the moment yt-dlp finishes reading the browser until Queenfisher has picked the site's cookies out; the same happens on Linux and macOS when the cache folder can't hold a pipe or Queenfisher runs as root (tried on Linux as root). On Linux and macOS that folder's contents can't be listed while a sign-in is being read, so other programs can't find the pipe or files by name. A real sign-in has been tried on Linux (Waterfox) and Windows 11 (Firefox). Finding the default browser works on Linux and Windows, including newer Windows 11 builds; on macOS it hasn't been tried yet, and Safari's cookies need Full Disk Access for Queenfisher (System Settings, Privacy & Security). On Windows, Chrome and Edge often lock their cookies away from other programs, so yt-dlp can't use them; Firefox-based browsers work.
- If fetching yt-dlp, ffmpeg or Deno fails (say, the network isn't up yet right after logging in), Queenfisher tries again a minute later and only then reports it. Tried on Windows with Queenfisher's network blocked at startup.
- Opening Queenfisher again brings the open window to the front on Wayland and Windows. On Windows only the open Queenfisher is now allowed to take the front, not any other program; that change hasn't been tried on Windows yet. On X11 desktops it sends the launch's own time for that, but it hasn't been tried in a real X11 session yet.
- Clicking Download before the preview is in leaves the sound part's size to a guess, so the bar can jump a little when the sound starts.
- Checked on Linux (KDE), Windows 11 and macOS 26 (Intel, in a virtual machine). The window frame and title bar are the system's own.
- YouTube previews show the picture and title right away, but the qualities and size still take a few seconds. Other sites take a few seconds for everything, since yt-dlp has to ask the site.
- The tray icon has been tried on KDE and Windows 11 (where it starts in the hidden icons, under the ^). GNOME shows tray icons only with an extension; without one, the tray setting is greyed out. On Wayland an app is never told it was minimized, so there only closing the window puts it in the tray; minimizing leaves it in the taskbar. On macOS the icon sits in the menu bar and a click opens its menu; a minimized window also stays in the Dock, as macOS keeps it there.
- AVI is re-encoded so old players can open it, which is slow for long videos. GIF is offered only for videos up to a minute, and even those make big files.
- Sizes shown for AVI, FLAC, ALAC and OGG are estimates, since ffmpeg makes those files during the download: for music and most videos they're within about a quarter, but very old or low-resolution videos can come out half or double the size shown.
- Skip sponsors only works on YouTube, and only for segments the SponsorBlock community has marked.
- Deno and ffmpeg are unpacked from the very bytes whose checksum was checked, so swapping the download meanwhile changes nothing. Each fetched file is checked before its first use and again after any change to it. Like any program, Queenfisher can't stop other programs running as you from changing its files: one that can change ffmpeg or Deno can change Queenfisher itself too.
- On Linux, a second Queenfisher looks for one already running through a socket file, and only trusts a socket that belongs to you. If the socket can't be set up at all, two Queenfisher windows can run at the same time.

## Credits

Icons from the [Tango Desktop Project](http://tango.freedesktop.org/) (public domain), see `resources/icons/COPYING-tango.txt`.

The fish icon is from Microsoft's [Fluent UI Emoji](https://github.com/microsoft/fluentui-emoji) (MIT License), see `packaging/COPYING-fish-icon.txt`.

## License

[GPL-3.0-or-later](LICENSE)
