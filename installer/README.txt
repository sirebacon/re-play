RE-Play: Resident Evil 2 in Parasite Eve PC

You need:
  - Parasite Eve PC, 0.18 or newer, set up and working
  - on Linux, the RE-Play for the same processor as your game: the zip ending in -linux-arm64 for arm64,
    or -linux for x86-64
  - your own Resident Evil 2 PlayStation disc image (a .cue file with its .bin beside it)

1. Unpack this whole zip.
2. Close the game and run the installer:
     Windows   double-click "Install RE-Play.cmd"
     macOS     double-click "Install RE-Play.command"
     Linux     open a terminal in this folder and run  sh install.sh
   It asks for the game's folder and your disc image's folder. You can drop each one on the window.
3. Start the game. Press F1, open Import, and wait for the scan to finish.
4. Load a save or start a game, then F1 > Play imported games > Start.

To update RE-Play, run the new version's installer. To remove it, delete re_play.dll (or .so or .dylib)
and resident-evil.pemod from the mods folder the installer names. Also delete the version record
.installed/sirebacon__re-play.ver in that folder.

If it doesn't show up, pe_mods.log says why. It is in the folder above that mods folder.

RE-Play contains no game data. It isn't made or approved by Capcom or Square Enix.
