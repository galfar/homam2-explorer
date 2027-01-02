HoMaM2 Explorer is licensed under the GNU General Public License, version 3. See the file LICENSE.
Its source code, including that of fheroes2, is at https://github.com/galfar/homam2-explorer/releases

It is an unofficial fan project, not affiliated with or endorsed by Ubisoft or the fheroes2 project.
Heroes of Might and Magic is a trademark of Ubisoft Entertainment. No files of the original game are included.


In every package
----------------

fheroes2, https://github.com/ihhub/fheroes2
  Program code: GNU General Public License, version 2 or later (fheroes2.txt).
  Artwork in files/data/resurrection.h2d: by the fheroes2 project, Creative Commons Attribution-ShareAlike 4.0
  (fheroes2-artwork.txt). It is not changed. The file names the author of each picture, open it in a text editor to see them.

libsmacker, https://libsmacker.sourceforge.net
  Copyright (C) 2012-2021 Greg Kennedy. GNU Lesser General Public License, version 2.1 or later (libsmacker.txt).


In the ZIP files for Windows and macOS, and in the AppImage
----------------------------------------------------------

Qt, https://www.qt.io
  Copyright (C) The Qt Company Ltd. and other contributors. GNU Lesser General Public License, version 3 (LGPL-3.0.txt),
  which adds to the GNU General Public License in the file LICENSE.
  The files qt*.spdx have the version, and the copyright notices and licenses of everything that Qt contains.
  Source code: https://download.qt.io/official_releases/qt/
  Qt is in separate library files. You may replace them with your own version of the same libraries.

SDL, SDL_mixer, FluidSynth and the libraries they use
  Windows and macOS: see the other files in this folder.
  On macOS, FluidSynth is a separate library file in HoMaM2 Explorer.app/Contents/Frameworks, like Qt. If you replace one
  of them, sign the app again: codesign --force --deep --sign - "HoMaM2 Explorer.app"
  AppImage: see usr/share/doc in it. To unpack it, start it with --appimage-extract


In the AppImage and the app for macOS
-------------------------------------

fheroes2.sf3, a SoundFont for MIDI music
  Based on GeneralUser GS 1.471, copyright (C) 1997-2015 S. Christian Collins, http://www.schristiancollins.com
  See GeneralUser-GS.txt for its license. The fheroes2 project removed the instruments that the music of the game does not
  use, and compressed the rest.
