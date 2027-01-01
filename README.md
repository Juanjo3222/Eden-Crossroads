<!--
# SPDX-FileCopyrightText: Copyright 2025 Eden Emulator Project

> **Discontinued (January 2027).** No more updates or support. What is already published stays available, as is.
# SPDX-License-Identifier: GPL-3.0-or-later

# SPDX-FileCopyrightText: 2018 yuzu Emulator Project
# SPDX-License-Identifier: GPL-2.0-or-later
-->
# Eden Crossroads: one emulator, every network that will have us

> What the original creators don't do, we do. Politely.

Unofficial Linux, Windows and Android builds of [eden-nx](https://github.com/denebblue/eden-nx), a fork of the Eden emulator,
where you pick which online network you play on. Formerly Eden PanDON'T. Based on tag `v1.4.8`, with three small compile
fixes so it builds on Linux. Three. Just putting that number out there.

It is not affiliated with or endorsed by the Eden, eden-nx, Pando, OpenPak, Rustendo or LinkSol teams. Report problems
here. We actually read them. Please do not take them to those teams.

## Online networks

Pick one in `Online > Online Network`, or turn online off. Four networks, one menu. They did not have to be introduced
to each other, but here we are.

| Network | Sign-in | Tried on Linux |
|---------|---------|----------------|
| [Pando](https://pandoproject.net) | yes | Splatoon 3 online, Super Mario Maker 2 reaches Course World |
| [OpenPak](https://openpak.org) | yes | Super Mario Maker 2 reaches Course World; Splatoon 3 connects, then asks for a new character |
| [Rustendo](https://rustendo.network) | yes, in the browser | Splatoon 3 connects and shows the current stages |
| [LinkSol](https://linksol.doughston.dev) | yes | Splatoon 3 connects and shows the current stages |

OpenPak, Rustendo and LinkSol are experimental. "Tried" means we saw it happen, not that a full match was played.
Splatoon 3 uses a patch published by Pando on every network; Eden downloads it on its own. A LinkSol sign-in expires
after a few hours: sign out and in again.
We could have written "supported" and let you find out.

LinkSol's server certificate is pinned as it was seen on December 31, 2026; its team has not confirmed it. Sign in there
with a password you use nowhere else.

## Why this exists

- **Linux:** yes, Linux. It turns out it was possible.
- **Choice:** your games, your network. Changing servers should not mean changing emulators.
- **Android:** published with its limitations written down. Transparency is free.
- **Windows:** built from this repository; not yet run on a Windows machine.

## Download

Get **this** build from [our releases](../../releases). The links further down belong to the original Eden project.
The network menu is in `v1.4.8-r2` and later; anything older is an Eden PanDON'T build, with Pando only.

## Android

The network menu made it to the phone too: `Online account > Network`. A Pando sign-in has been tried on a real phone,
and an OpenPak one in Waydroid. Rustendo and LinkSol have not. Said here so nobody has to find out on their own.

Mario Kart 8 reaches online play on a real phone. An actual one. A completed race is not yet confirmed.

The Android build has a basic online client: browser sign-in, the account card, NPLN patch preparation and BCAT
download. What's missing, in writing. You're welcome: friends, presence and notifications are not ported, and other games
are untested on Android. See the release notes.

```sh
cd src/android && ./gradlew assembleMainlineRelease
```

## Credits

- [Eden](https://git.eden-emu.dev/eden-emu/eden) and its contributors: the emulator itself
- [yuzu](https://yuzu-mirror.github.io/) and Sudachi: the projects Eden derives from
- [eden-nx](https://github.com/denebblue/eden-nx) (denebblue, alyeri and contributors): the online support this build is based on
- [Pando](https://pandoproject.net), [OpenPak](https://openpak.org), [Rustendo](https://rustendo.network) and
  [LinkSol](https://linksol.doughston.dev): the online services this build connects to (thank you, sincerely)
- [OpenPak Harbor](https://github.com/openpak/harbor) (tobagin and OpenPak): the network profile, certificate and sign-in
  code. Some of those files are AGPL-3.0-only; their headers say which
- [Rustendo's backend](https://github.com/RustendoNetwork/Backend): the account API the sign-in is written against
- [OpenJinx](https://github.com/KKiiya/OpenJinx) (KKiiya): how to talk to LinkSol
- [Anylinux-AppImages](https://github.com/pkgforge-dev/Anylinux-AppImages) (pkgforge-dev): AppImage packaging

## Building on Linux

See the [build guide](docs/Build.md). This build was made on CachyOS with:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DYUZU_TESTS=OFF -DBUILD_TESTING=OFF -DYUZU_USE_BUNDLED_OPENSSL=ON
ninja -C build
```
## Original Eden README

> Looking for **this** build? Get it from [our releases](../../releases).

This repository is a modified fork of [eden-nx](https://github.com/denebblue/eden-nx), a fork of the Eden emulator, started on December 26, 2026. Licensed under GPLv3 (or later); see LICENSE.txt.

Eden is licensed under the GPLv3 (or any later version). Refer to the [LICENSE.txt](https://git.eden-emu.dev/eden-emu/eden/src/branch/master/LICENSE.txt) file.
