VBoy Color manual BoxArt and game details
===========================================

Put your own cover pictures in this BoxArt folder.
The name before .png / .jpg / .jpeg must exactly match the ROM filename
(before .vb, .vboy or another game ROM extension).

Examples:
  roms/_Virtual Color Breakout (HB).vb
  roms/BoxArt/_Virtual Color Breakout (HB).png

  roms/Nester's Funky Bowling (USA).vb
  roms/BoxArt/Nester's Funky Bowling (USA).jpg

Images display in a square without stretching their proportions: tall or
wide images are fitted over a subtle blurred background.

Game categories and scores are saved to "metadata.tsv" in this folder
automatically when edited in Library > Select / Left Stick Click > Game
options. These files are portable: copy your BoxArt folder to a new build.
VR and non-VR Windows apps share the same data when they use the same ROM
folder. If you set a different Games folder under Settings > Folders,
create a BoxArt subfolder there.

metadata.tsv format (UTF-8, TAB-separated, one game per line):
  ROM file stem<TAB>Official|Unreleased|Homebrew<TAB>score 0..100 or blank
Games without a score appear at the end of the Score sort.
No box art is automatically downloaded from the internet.
If you have no cover for a game, VBoy Color can generate a square
title-screen fallback.
