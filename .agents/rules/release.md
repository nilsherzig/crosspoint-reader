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

A release publishes a firmware binary. Create one only when the human asks.

1. Raise `version` under `[crosspoint]` in `platformio.ini` and commit it.
2. Push `develop`. Nothing runs on a push. To check the commit before the
   release, start the checks by hand: `gh workflow run ci.yml --ref develop`.
3. Create the release on that commit:
   `gh release create <version> -R nilsherzig/crosspoint-reader --target develop --title <version> --notes "<what changed>"`
4. `release.yml` starts on publication. It runs the format check, cppcheck,
   and the host tests, checks that the tag equals the `platformio.ini` version,
   and builds `x4pro-gh_release`. Only when all of that passes does it attach
   `crosspoint-<version>-x4pro.bin` and `LICENSE`.
5. Confirm the asset is attached:
   `gh api repos/nilsherzig/crosspoint-reader/releases/latest --jq '.tag_name, .assets[].name'`

Until step 4 finishes, the release exists without firmware and the device
reports no update. The same holds when a check fails: fix the cause, raise the
version again, and create a new release. The human installs the update on the device from
Settings → System and checks the result.
