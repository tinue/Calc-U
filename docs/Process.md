# Development and releases

How a product's next version is developed and released from this
repository (ReleaseIt with `branching: trunk`; its README, "Several
products in one repository"). The example is
Calc-U-59 3.1.0 after 3.0.0; Calc-U-1600 and Calc-U-1403 work the same
with `-C products/calc-u-1600` / `-C products/calc-u-1403` and their tags
`calc-u-1600-v…` / `calc-u-1403-v…`.

- `main` is the only long-lived branch. There are no `dev-x.y.z` branches
  and no squash: a release only tags a commit on `main`.
- Only finished work is merged into `main`: a pre-release is always cut
  from it, and there is no dev branch to hold half-done work.
- Every product builds from the same `main`. A library change made for one
  product ships in the others with their next release, so every product's
  tests stay green on `main`.
- The `history` branch is frozen by the GitHub ruleset `history`; lift
  the ruleset before adding to it.

### A new version

1. **Bump the version**, once, on `main` (pushed, clean index):
   `release -C products/calc-u-59 --next`. It cuts no branch: it sets the
   version to 3.1.0 (in the Xcode project; Calc-U-1600's is in its
   `frontends/qt6/CMakeLists.txt`, Calc-U-1403's in its `CMakeLists.txt`),
   adds
   `## [3.1.0] - work in progress` to the product's `CHANGELOG.md` and
   commits "Bump Calc-U-59 version to 3.1.0" on `main`.
2. **One short branch per change**, not one per release:
   `git switch -c <topic> main`, commit the change with its line under
   `## [3.1.0]` in the CHANGELOG, then
   `git switch main && git merge --no-ff <topic> && git branch -d <topic>`.
   Repeat until 3.1.0 is complete. Work on another product merges into
   `main` in the meantime.
3. **Pre-release**, as often as needed, on `main`:
   `release -C products/calc-u-59`. It sets or moves the tag
   `calc-u-59-v3.1.0-pre` to the current `main` and dispatches
   `.github/workflows/calc-u-59.yml` (with `qt-desktop.yml`) for the macOS DMG, Windows, Linux,
   the web client and the help (Calc-U-1403 has none). The iOS app goes to TestFlight with
   `release ios`; in App Store Connect it is not offered on Macs (the
   Mac app is the Qt6 DMG).
4. **Release candidate**: `release -C products/calc-u-59 --rc` dates the
   CHANGELOG entry, commits it on `main` and cuts the pre-release again;
   `--reopen` opens the entry again.
5. **Release**: `release -C products/calc-u-59 --release` puts the tag
   `calc-u-59-v3.1.0` on the commit of the `-pre` tag, even if `main` has
   moved on since (for example by work on another product), and turns
   the pre-release into the release, never marked "Latest".
6. Start the next version with step 1 (`--next`, 3.2.0).

### Pins and the release train

Calc-U-1600 and Calc-U-1403 are built against a Sharp-Data-Exchange
release, `vendor/sharpdx/` (`pins:` in their `release.yaml`):
`release -C products/calc-u-1600 pin sharpdx` re-pins it to the newest
one, for both products. `--rc` and `--release` refuse a pin on a `-pre`
tag.

`release-train.yaml` names the projects that pin each other (cuasm,
Sharp-Data-Exchange, Calc-U-SDK, Calc-U-1600, Calc-U-1403 and the site).
From the directory of a product (`status` from anywhere):

- `release train status` shows how each one stands, and its pins;
- `release train` makes pre-releases in the order of the pins, each
  pinned to the pre-releases before it; `release train --rc` makes
  release candidates the same way;
- `release train --release` releases the candidates, each re-pinned to
  the releases before it; the site it only tells what to re-pin;
- `release train --next` starts the next versions;
- `release train --local` builds them from the checkouts as they are,
  without a release; `release -C products/calc-u-1600 --local` builds
  one.

With `--dry-run` each shows its plan and changes nothing.

The train runs up to the product it is started in. It works on that
product and on what it is built on; the others that pin one of these are
only re-pinned. With `release -C products/calc-u-1600 train --rc` it
works on cuasm, Sharp-Data-Exchange and Calc-U-1600, and re-pins
Calc-U-SDK and Calc-U-1403. Started in cuasm it works on cuasm alone,
and re-pins Sharp-Data-Exchange and Calc-U-SDK. `--next` and `--local`
re-pin nothing.

Outside a product, as at the top of this repository, the train refuses
to start. So it does in Calc-U-59, which pins nothing and is not in the
train.

### What a build shows

The About and the version line of the Settings show
`Version <version>[-<build number>] (<build ID>)`, in every frontend of
every product. The build number is the iOS app's
(`CURRENT_PROJECT_VERSION`; 3.0.0-0); Qt and the web have none. The build
ID comes from `tools/build-id.cmake`, at each build, as do About's
Support Information rows **Package** (DMG, AppImage, Windows installer
from the package jobs, else self-built) and **Built** (the build's time
in UTC):

| Build | Build ID |
|---|---|
| Release candidate, and so the release | `a015f34`: the commit |
| Pre-release, and a local build before the release | `pre-a015f34`: the product's CHANGELOG entry is still "work in progress" |
| A build with changes not committed | `pre-a015f34-dirty` |

`--rc` dates the entry before it builds, so the build that becomes the
release has no `pre-`; `--release` builds nothing.

### A patch of a released version

A fix for 3.0.0 while 3.1.0 is in progress goes on a maintenance branch
cut from the release tag:

```
git switch -c calc-u-59/3.0.x calc-u-59-v3.0.0
```

There, `release -C products/calc-u-59 --next --version 3.0.1` bumps the
version (the default bump is minor), the fix is committed with its line
under `## [3.0.1]`, and the release runs there with the same `release`
commands (steps 3 to 5). The fix then also goes into `main`, by a merge or a
cherry-pick.
