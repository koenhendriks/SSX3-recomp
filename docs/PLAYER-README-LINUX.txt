SSX 3 -- static recompilation for Linux (AppImage)
==================================================

One file with everything in it: the launcher, the game program for the PAL and
the NTSC-U disc, and the HD textures. Nothing to install, nothing to build.

1. Make SSX3-recomp-x86_64.AppImage executable: right-click it, Properties,
   Permissions, "Allow executing" (or: chmod +x SSX3-recomp-x86_64.AppImage).

2. You need your own copy of SSX 3 for the original Xbox: the disc image
   (.iso), or a folder with its files (default.xbe and the data folder).
   No game files are included here.

3. Start the AppImage. Press "Disc image..." or "Folder..." (or type the path,
   or drop the .iso or the folder on the window), then Play. The PAL (European)
   disc is the best tested; NTSC-U (North American) also plays, its support is
   in beta.
   Shorter: put the .iso, or a folder named "game" with default.xbe and data in
   it, beside the AppImage. It is then found by itself.

Requirements
  - 64-bit x86, glibc 2.31 or newer (SteamOS 3, Bazzite, Arch, Fedora,
    Ubuntu 22.04 and newer)
  - A graphics card with a Vulkan 1.3 driver, and the Vulkan loader
    (libvulkan1 / vulkan-loader / vulkan-icd-loader; desktops have it)
  - The two buttons for choosing files use zenity or kdialog; without them,
    type the path

RecompLauncher (https://recomplauncher.com) installs and updates this game too:
pick your disc image or folder there once, and Play starts the game directly.
Everything is then in the "recompdata" folder of that install, not in the place
named under "Where your files are".

Steam Deck, or Steam on any PC
  1. In desktop mode: put the AppImage in a folder you keep, such as
     ~/Applications, make it executable, and start it once to choose your game
     files (or put the .iso beside it, see 3 above).
  2. Steam: Games > Add a Non-Steam Game to My Library > Browse, choose the
     AppImage ("All files" if it is not shown), Add Selected Programs.
  3. In Steam, right-click the new entry > Properties. Launch options:
         --play
     This starts the game at once with the settings saved in the launcher, so
     a controller is all you need. Leave "Force the use of a specific Steam
     Play compatibility tool" off: this is not a Windows program.
  4. It is now in gaming mode under Library > Non-Steam.
  To change settings: in desktop mode start the AppImage without --play, or
  use the menu in the game (Back + Start on the controller, F1 on a keyboard;
  "Save as launcher defaults" keeps the choices).
  With --play and no game files chosen yet, the launcher opens instead: the
  Deck's trackpad and touch screen work in it.

Where your files are
  ~/.local/share/ssx3-recomp (or $XDG_DATA_HOME/ssx3-recomp):
    saves/         your saves: copy this folder to keep or move them
                   ("Open save files" in the launcher opens it)
    launcher.ini   settings       keys.ini   keys and buttons, if you make one
    mods/          asset mods     (keys.example.ini shows how)
    logs/          one log per session, and the F12 pictures
    system/        the emulated hard disk
  The game folder is only read. The first start copies saves you already have
  from the game folder (UDATA) or from a build you made yourself
  (~/.local/share/xboxrecomp); the originals stay.
  A new version: replace the AppImage. Nothing above changes.
  To use another folder, set SSX3_DATA_DIR.

If it does not start
  - "fuse" or "fusermount" in the message: your system cannot mount AppImages.
    Start it with --appimage-extract-and-run (slow: it unpacks every time), or
    unpack it once with --appimage-extract and start squashfs-root/AppRun.
  - Start it in a terminal to see its messages; send that text, or the newest
    file in logs/, with your report.

Controls
  An Xbox-style, PlayStation or Steam Deck controller works without setup. For
  Multi Play plug in two or more before pressing Play.
  Keyboard (player 1): Enter = Start, Z X A S = A B X Y, arrows = d-pad.
  F11 or Alt+Enter: fullscreen.  F3: FPS counter.  F1: settings menu. "Achievements"
  there opens the list of the game's 50 achievements; cheats give none.
  F12 (or both thumbsticks clicked together): mark a problem in the log, with a
  picture.

HD textures
  Bl4ckH4nd's HD texture pack for SSX 3 (made for the PS2 version, used with
  permission: https://gbatemp.net/threads/my-ps2-packs.621422/). The "HD
  textures" box in the launcher turns it off.
