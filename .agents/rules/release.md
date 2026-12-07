## Releases and OTA Updates

### How the device finds an update

`src/network/OtaUpdater.cpp` asks GitHub for the latest release of
`nilsherzig/crosspoint-reader` and looks for the asset
`crosspoint-<tag>-x4pro.bin`. The update is offered only when the first three
numbers of the tag are higher than the numbers of the installed version. A
development build reports `<version>-<branch>-<sha>`, so it compares as
`<version>`.

Three things follow:

- Each release needs a higher `version` in `platformio.ini` than the last one.
- The tag is the plain version, for example `2.0.2`. A `v` prefix breaks the
  asset name the device looks for.
- Publish a normal release. GitHub's "latest" skips drafts and prereleases.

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
