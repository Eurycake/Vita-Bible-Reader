# Vita Bible Reader

An offline Bible reader homebrew app for the PlayStation Vita, built with [VitaSDK](https://vitasdk.org/) and `libvita2d`.

## Installation

You do not need to build anything. Just grab the release VPK and install it on a HENkaku or Enso PS Vita:

1. Download **`VitaBibleReader.vpk`** from the [Releases](../../releases) page.
2. Copy it to your PS Vita and install it with **VitaShell**.
3. Open **Vita Bible Reader** from the LiveArea, then download a Bible in-app or import your own local files.

## Features

- **Offline reading with up to a thousand+ Bible translations** (separate from the app UI language):
  - **Built-in Catalog:** 32 open-licensed and public-domain translations across 17 languages/categories ready to download directly on the Vita.
  - **GitHub Discover:** Browse and download compatible Bible files from public GitHub repos right on the device. Depending on available repos, this gives you access to up to a thousand+ translations across hundreds of languages.
  - **Local Import:** Drop compatible `.xml` (OSIS, USFX, Zefania, or `<book>/<chapter>/<verse>`) or `.txt` files into `ux0:data/VitaBible/import/` to import them offline.
- **Built-in Reading Guides:** 20 guided Bible studies featuring **The Good News** at the top plus 19 "when you're feeling..." guides (Anxious, Sad, Afraid, Angry, Lonely, Tired, Guilty, Hopeless, Overwhelmed, Weak, Doubting, Grateful, Happy, and struggles like Pride, Greed, Lust, Envy, Overindulgence, and Laziness). Each guide pulls its passages live from whichever translation you are using, with background context, one-tap jump to the full chapter, structured **Observe, Truth, Apply, Reflect, and Pray** sections, and saved personal notes for each topic.
- **Broad multi-script support:** Renders Latin, Cyrillic, Greek (monotonic and polytonic), Korean, Chinese, Japanese (via Vita system fonts), Arabic (with contextual shaping and right-to-left layout), Hebrew, Armenian, Georgian, Ethiopic, Devanagari, Bengali, Tamil, Telugu, Malayalam, Gujarati, Gurmukhi, Kannada, Thai, Myanmar, and Khmer.
- **Three reading layouts:** Scroll (continuous chapter scrolling), One Page, and Book (2-page spread) with animated 3D page flips.
- **Parallel mode:** Read two Bible translations side by side.
- **Study tools:** Bookmarks, multi-color verse highlights, personal notes, and a Verse of the Day card on the Home screen.
- **Fast search and navigation:** Full-text verse search, fuzzy book-name matching (including quick `Book Chapter:Verse` jumps), and a quick Book/Chapter picker.
- **Custom themes and typography:** Light and Dark modes, Material accent themes, adjustable text sizes, bold text toggle, and Montserrat fonts.
- **Full Vita controls:** Works with both physical buttons (D-pad, analog sticks, triggers, face buttons) and the touchscreen.
- **44 app UI languages and 68-language book names:** Optional translations for menus and Reading Guides, plus translated Bible book names across 68 languages that follow your app language or active Bible translation.

## Changelog

### v1.0.1 (Hotfix)
- **Fixed unreadable non-Latin scripts:** Fixed rendering for Korean, Chinese, Japanese, Arabic (with RTL and shaping), Hebrew, Greek, Indic, Southeast Asian, Armenian, Georgian, and Ethiopic scripts.
- **Fixed untranslated book names:** Bible book names now translate across 68 languages instead of staying in English.
- **Fixed page-flip glitch and lag:** Fixed the top-left page-flip artifact and reduced micro-lag when flipping pages and reading non-Latin chapters.
- **Fixed Import search crash:** Fixed a crash after marking a Bible version in Import and running a search.

### v1.0.0
- Initial release.

## Why I Made This

There wasn't a dedicated Bible reader for the PlayStation Vita, so I wanted to make one. **Vita means life, and Jesus is Life.**

This project was built with the help of AI, specifically **Claude** and **Antigravity (Gemini)**. That said, every part of the app was made under my own design and direction, including the Reading Guides that I personally put together to help my fellow followers of Christ. I hope this is a blessing to anyone who still carries and enjoys their Vita.

## Legality and Licensing

- **No bundled Scripture or copyrighted text:** This app and its compiled VPK contain zero bundled Bible text or copyrighted works.
- **Open-licensed and public-domain default catalog:** The built-in catalog (`data/versions.txt`) only indexes open-licensed and public-domain works from [`seven1m/open-bibles`](https://github.com/seven1m/open-bibles).
- **Third-party repos and local imports:** Any external GitHub repositories or local files are downloaded and used solely at the user's discretion. This app and its developer(s) expressly disclaim all responsibility and liability whatsoever for external sources, copyrighted materials, or their use.
- **Open-source homebrew:** Built completely with the open-source [VitaSDK](https://vitasdk.org/) toolchain and open-source libraries. No proprietary Sony SDK files are used or included.
- **Licenses:**
  - App source code: MIT License ([`LICENSE`](LICENSE))
  - Bundled fonts (Montserrat, Google Noto Sans, DejaVu Sans): SIL Open Font License 1.1 / Bitstream Vera & Public Domain ([`LICENSE-FONTS.txt`](LICENSE-FONTS.txt), [`THIRD_PARTY_NOTICES.txt`](THIRD_PARTY_NOTICES.txt))
  - Third-party notices: [`THIRD_PARTY_NOTICES.txt`](THIRD_PARTY_NOTICES.txt)

## Building from Source (Developers Only)

Regular users should just download `VitaBibleReader.vpk` from Releases. If you want to compile it yourself:

1. Install [VitaSDK](https://vitasdk.org/) (set `VITASDK` if it is not at `C:\vitasdk`).
2. Run `build.bat` (Command Prompt) or `build.ps1` (PowerShell) to build `VitaBibleReader.vpk`.

### Repository Layout

- `main.c`: PS Vita app source code
- `guide_data.h`: Topical Reading Guide lessons (verse references and study notes only, no bundled Scripture text)
- `build.ps1` / `build.bat`: VitaSDK build and VPK packaging scripts
- `gen_versions.py`: Regenerates `data/versions.txt` from the open-licensed/public-domain catalog index
- `convert.py`: Optional script to convert local `<book>/<chapter>/<verse>` XML files to compact `.txt` format
- `make_icon.py`: Fallback placeholder icon script (only runs if `sce_sys/icon0.png` is missing)
- `data/`: Bundled Montserrat fonts, `fonts/` script fallback fonts (DejaVu Sans + Google Noto Sans), `books.txt` (68-language book names), default `versions.txt` catalog index, and `guide/` localized Reading Guide packs
- `sce_sys/`: LiveArea assets (`icon0.png`, `livearea/contents/bg.png`, `livearea/contents/startup.png`, `livearea/contents/template.xml`)
- `LICENSE`, `LICENSE-FONTS.txt`, `THIRD_PARTY_NOTICES.txt`: Software, font, and third-party notices

## Contributors
- **Eurycake**
- **Antigravity (Gemini)**
- **Claude**

Thanks for checking it out!
