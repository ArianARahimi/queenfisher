## What's new

### Fixed

- Windows: MP4 downloads no longer fail at the final check when Windows Security blocks part of ffmpeg. Queenfisher now fetches ffmpeg's static build, two programs and no DLLs.
- Stopping or removing a download no longer deletes another download of the same video in a different format.
- The progress bar no longer jumps when you click Download before the preview is in.
- On a Mac, when macOS keeps Safari's sign-in private, Queenfisher now says where to allow it instead of showing an error code.
- The "already downloaded" question and tooltips show a site's title exactly as written.

### Security

- Fetched ffmpeg and Deno zips are checked against their checksum before anything unpacks them.
- Browser sign-in is never offered for a shared domain ending like co.uk or github.io, so one site's sign-in can't reach other sites under it.
- The Linux AppImage now uses your system's OpenSSL, so your distribution's security updates reach Queenfisher right away.
- The Windows build runs in a build image fixed by its checksum.
