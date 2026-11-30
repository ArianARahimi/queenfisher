## What's new

### New

- On Linux and macOS, an installed ffmpeg older than 5.1 now shows in the status bar (hover it for why), not only in the log. Newer ffmpeg fixes bugs in reading media files.

### Security

- Releases are now signed. `SHA256SUMS` carries a signature from Queenfisher's release key, which never leaves the maintainer's computer, and before signing every file is checked to be the one GitHub Actions built from the release commit.
- Queenfisher only tells you about a new version when that release's signature checks out, so even someone who took over the GitHub account couldn't announce a fake one. This works from this version on.
