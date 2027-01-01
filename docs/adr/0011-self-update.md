# ADR 0011: SSX Universe updates itself from signed releases

- **Status:** Accepted (2026-12-29), from 0.0.2 on. The project owner's choice: updates come from https://ssxuniverse.com/v1/update/ on the channel `release`, signed with a key that only they hold, with a second one as a spare. Builds without these look for nothing.

## Context

Players need to hear of a new version and get it without copying files about. The owner wants one place that is the truth about versions: a
GitHub release, which the website, the server (`SSX Online Server`) and the game only point to. Whoever gets into that account, or into the
server, must not be able to send a program to every player.

## Decision

- **Two files describe a release**, `update.json` and `update.json.sig`, at a base address to which the game adds the names. The JSON has the
  channel, the version, notes in plain text, the importers' versions and, per platform, the zip's address, size and SHA-256 and every file's.
- **It is signed**: ECDSA on P-256 over the SHA-256 of `"SSX Universe update 1\n"` and the exact bytes of the JSON. The game checks that
  before it reads the JSON, with public keys built into it (up to two, so that one can be a spare). The system's own cryptography and https
  client do it (`engine/platform/src/http.cpp`, BCrypt and WinHTTP), so there is no new dependency.
  On Linux they are libcurl and OpenSSL's libcrypto: the system's own as well, but new dependencies there (`third_party/README.md`).
- **Only upwards, only when asked.** A version is three numbers; only a higher one of the same channel is offered, on the main screen with
  nothing running, and nothing is downloaded before the player presses Update. The look-up sends nothing about the player.
- **A button** left of Discord looks for one when pressed; while there is one that was put off, it reads "Update now" and gets it. It is only there when updates come from somewhere.
- **Files listed in the JSON are all that is touched** (`install::UpdatePath`): never `portable.ini`, `Data` or a path that leads out of the folder.
- **All files or none** (`engine/install/src/update.cpp`). They are unpacked into `.ssx-update/new` in the program's folder and checked; the new
  program is started once with `--is-version=` to see that it runs on this computer; then each old file is renamed into `.ssx-update/old` and
  the new one into its place, the program last. A journal on the disk says what is being done, so the next start finishes or undoes it. The
  old files go once the new version has shown the launcher for a moment; if it doesn't get that far in two starts, the third puts the old one back.
- **On Linux** (from 0.0.7) the package is the AppImage itself: its `files` list one file with the download's own size and hash. It takes the
  place of the running one under the name that has, and the rest is as on Windows (`docs/linux.md`).
- **A build for players** is configured with `SSX_RELEASE_BUILD=ON` and doesn't take `--update-from` and `--update-key`. Its address, public
  key and channel are built in: `SSX_UPDATE_FROM`, `SSX_UPDATE_KEY` and `SSX_UPDATE_CHANNEL`. The address stays the same wherever the zip
  is, since that is in the signed file: it only has to be https, and may lead on to another https address, as GitHub's do.

## Alternatives considered

- **A helper program** that swaps the files after the launcher ends: one more thing to ship and to keep from being misused. Windows lets a
  running program be renamed, so it isn't needed.
- **Trusting https alone:** then the account and the server are each enough to reach every player.
- **An installer:** needs administrator rights and a place of its own; the portable zip has neither.

## Consequences

- Between the last two renames there is a moment without a program under its name. After a power cut just then, it is in `.ssx-update/old`.
- A folder that can't be written to, such as one under Program Files, can't be updated: the launcher says so.
- Several launchers open from one folder: the update asks to close the others first.
- Going back to an older version is by hand. Windows may still warn of an unknown publisher; only a bought certificate changes that.
- Windows and Linux. Android can lead to the download page.

## Trying it out

Give two builds different versions with `-DSSX_VERSION=0.0.1` and `-DSSX_VERSION=0.0.2`, put the first in a folder of its own with a
`portable.ini`, serve the second, and start the first with `--update-from=http://127.0.0.1:<port>/ --update-key=<file with the public key in hex>`.
