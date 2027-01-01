# Credits

Fun Drastic — name and concept: **tenlevels**.

Fun Drastic is a frontend and compatibility layer; the work below is other
people's, and it is what makes Fun Drastic possible.

## The emulator

- **DraStic** — Nintendo DS emulator by **Exophase** (with Lordus and slaanesh).
  Proprietary freeware; all emulation is DraStic's. Fun Drastic hooks the
  publicly distributed binaries unmodified and is **not affiliated with or
  endorsed by** Exophase.
- **DraStic free BIOS** — the drop-in ARM7/ARM9 BIOS replacement bundled with
  DraStic, used so no Nintendo BIOS files are required.

## Dual panel and LCD masks

- **[lincolnpomper](https://github.com/lincolnpomper)** — the RG DS Plus
  adaptation in [drastic-ui-plus](https://github.com/lincolnpomper/drastic-ui-plus)
  (and pull request #7 here). Taken from it, under the same licence: touching
  the panel as the DS stylus, switching DraStic's own fast-forward live, and
  the LCD grid, LCD1x and LCD3x masks with their tests.
- **[dapass5](https://github.com/dapass5)** — keeping the screens known in
  high-resolution 3D (pull request #8).
- **Gigaherz** — public-domain
  [LCD3x shader distributed with RetroArch](https://github.com/libretro/slang-shaders/blob/master/handheld/shaders/lcd3x.slang),
  the basis of the LCD3x and LCD1x masks.

## Libraries

- **SDL2** — Simple DirectMedia Layer (zlib license). Fun Drastic targets the
  SDL2 API; DraStic's own SDL2 provides it at run time.
- **stb_image** and **stb_truetype** — image loading and TrueType rasterising
  by Sean Barrett (public domain / MIT).

## Taken from other projects

- **[SuperDrastic](https://github.com/Bananalinux/SuperDrastic)** — MIT
  License, Copyright (c) 2026 JorreFog and the SuperDrastic contributors. Its
  finding of why DraStic sometimes shows no frame, and the fix, are in
  `src/superdrastic/` with its license.

## Fonts

- **Noto Sans CJK SC** (shipped as `fonts/Translate.otf`) — Google, under the
  SIL Open Font License 1.1. Renders translated menus, including Chinese. The
  default menu uses Fun Drastic's own built-in bitmap font; this font is used
  only for languages the bitmap font can't draw.

## Translations

- **Korean** (`ko_KR`) — **cumasterns-cpu**.

## Data

- **usrcheat.dat** — community-maintained DS cheat database, assembled over
  many years by the DS cheat scene.
- **game_database.xml** — DraStic's save-type database.

## Per-device packages

A CFW/device package may bundle its own extras — a theme font, an SDL stack,
libraries specific to that firmware. Those carry their own credits in their
target folder, not here.

## Trademarks

Nintendo, Nintendo DS, and all game titles are trademarks of their respective
owners. Fun Drastic contains no Nintendo code, art, or assets; theme names
are color-palette names only.
