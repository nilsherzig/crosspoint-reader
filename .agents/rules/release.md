## Releases and OTA Updates

### How the device finds an update

`src/network/OtaUpdater.cpp` reads the release list of
`nilsherzig/crosspoint-reader`, ten releases at a time with the newest first. It
takes the highest version that has an image for the device,
`crosspoint-<tag>-x4pro.bin` on the X4 Pro, and stops at the first page with a
match. A release without that asset is passed over, so each device finds its own
last update. The update is offered only when the first three
numbers of the tag are higher than the numbers of the installed version. A
development build reports `<version>-<branch>-<sha>`, so it compares as
`<version>`.

Three things follow:

- Each release needs a higher `version` in `platformio.ini` than the last one.
- The tag is the plain version, for example `2.0.2`. A `v` prefix breaks the
  asset name the device looks for.
- Publish a normal release. The device skips prereleases and cannot see drafts.

### Release steps

A release publishes a firmware binary. Raise the version only when the human
asks for a release.

1. Raise `version` under `[crosspoint]` in `platformio.ini` and commit it.
2. Push `develop`. `release.yml` starts on every push to `develop` and stops
   early when a release for the `platformio.ini` version exists.
3. Otherwise it runs the format check, cppcheck, and the host tests, and builds
   `x4pro-gh_release`. Only when all of that passes does it create the release
   with the tag `<version>` on the pushed commit and attach
   `crosspoint-<version>-x4pro.bin` and `LICENSE`. The notes are GitHub's
   generated list of changes.
4. Confirm the release and its asset:
   `gh api repos/nilsherzig/crosspoint-reader/releases/latest --jq '.tag_name, .assets[].name'`

When a check or the build fails, no release is created: fix the cause and push
again; the version does not need another bump. To run the checks without a
release, start them by hand: `gh workflow run ci.yml --ref <branch>`. The human
installs the update on the device from Settings → System and checks the result.

### X4 Classic simple build

The X4 Classic runs the simple build (`x4c-simple`). Its board tag is
`x4c-simple`, so its OTA check looks for `crosspoint-<tag>-x4c-simple.bin`, and
the update paths reject a full `x4c` image. A normal release does not contain
that asset, so the device passes it over and finds the last release that does.
Versions up to 2.0.14 check only the latest release.

Build the image only when the X4 Classic needs a remote update:

1. Make sure the release for the current `version` exists (release steps above).
2. `gh workflow run release-x4c-simple.yml --ref develop`. The workflow checks
   out the release tag, builds `x4c-simple-gh_release`, and attaches
   `crosspoint-<version>-x4c-simple.bin` to that release.
3. On the X4 Classic, Settings → System → update. The offer appears when that
   version is higher than the installed one, also after newer X4 Pro releases.

For the first install, or when OTA is not possible, flash over USB:
`pio run -e x4c-simple-gh_release -t upload`.
