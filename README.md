<!--
# SPDX-FileCopyrightText: Copyright 2025 Eden Emulator Project
# SPDX-License-Identifier: GPL-3.0-or-later

# SPDX-FileCopyrightText: 2018 yuzu Emulator Project
# SPDX-License-Identifier: GPL-2.0-or-later
-->
# Eden PanDON'T: the builds Pando won't give you (yet)

> What the original creators don't do, we do. Politely.

Unofficial Linux and Android builds of [eden-nx](https://github.com/denebblue/eden-nx), a fork of the Eden emulator
with online support. Based on tag `v1.4.8`, with three small compile fixes so it builds on Linux.
Three. Just putting that number out there.

It is not affiliated with or endorsed by the Eden, eden-nx or Pando teams. Please report problems
with this Linux build here, not to them. We actually expect to read them.

## Why this exists

- **Linux:** some people were waiting for it. We decided to stop waiting.
- **Android:** an early preview, published with its limitations written down. Transparency is free.

## Download

Get **this** build from [our releases](../../releases). The links further down belong to the original Eden project.

## Android (preview)

There is an early Android build with a basic online client: browser sign-in, the account card,
NPLN patch preparation and BCAT download. Friends, presence and notifications are not ported.
It has only been tried in Waydroid, where games do not start. See the pre-release notes.
We would rather tell you now than let you find out.

```sh
cd src/android && ./gradlew assembleMainlineRelease
```

## Credits

- [Eden](https://git.eden-emu.dev/eden-emu/eden) and its contributors: the emulator itself
- [yuzu](https://yuzu-mirror.github.io/) and Sudachi: the projects Eden derives from
- [eden-nx](https://github.com/denebblue/eden-nx) (denebblue, alyeri and contributors): the online support this build is based on
- [Pando](https://pandoproject.net): the online services this build connects to (thank you, sincerely)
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
