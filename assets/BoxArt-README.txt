VBoy Color manual BoxArt and game details
==========================================

Place your own PNG, JPG or JPEG cover pictures here. The filename stem
must match the .vb ROM exactly. For example:
  roms/Bound High.vb
  roms/BoxArt/Bound High.png

Square images fit best. Manual images are fitted without stretching;
they always take priority over downloaded or generated artwork.

Library > release SEL (VB mode), L3 (standard mode), or Edit > Game details
lets you set a category, whole-number score from 0 to 100 (blank for
unrated), and favorite. These are stored automatically in metadata.tsv.

UTF-8, tab-separated metadata format:
  id:CRC32-size<TAB>category<TAB>score<TAB>favorite
CRC32 is eight lowercase hexadecimal digits and size is the decimal
ROM length in bytes. Categories: Official, Unreleased, Homebrew, or
Unassigned (explicit override), or blank (automatic category). Score: 0-100 or blank. Favorite: favorite or blank.
Recognized titles get automatic categories; manual category choices take
priority, including explicit Unassigned. Defaults alone write no data.
Identical ROM bytes share explicit metadata, even after renaming. Different
ROM revisions may have separate IDs. No legacy filename migration
is included. Manual artwork and .srm saves remain filename-based.

The two Windows apps share these annotations when using the same
ROM folder. Back up metadata.tsv and your covers. If choosing a
different Games folder, create its own BoxArt subfolder.

Settings > Library > Download box art governs optional remote covers.
Known game titles can match catalogue covers despite changed trailing
region/revision/translation tags or capitalization and punctuation.
Manual covers still use the exact ROM filename stem.
Make thumbnails again rebuilds generated title-screen fallbacks
without modifying manual artwork or metadata. Generated captures
may be imperfect; use a matching manual cover as a workaround.
