# The film

D4WN films itself: a song written by hand, played by the real program, with a real mouse. Linux only, never in a release.

1. `cmake -DD4WN_FILM=ON ...`, target `SwtdDaw`. The drum machines and synths of the song as Linux VST3s in `~/.vst3/SWTDR34MZ` (HERZRASEN, DICHT, T000R!, DR34MLESS).
2. `python3 sounds.py audio` (voice and noises), `python3 song.py audio <homepage folder>/hub.json song.json` (the song; the homepage as a folder: its pictures).
3. `Xvfb :77 -screen 0 3200x1800x24`, then `D4WN --film song.json script.txt out` (`stills 7`: only every 7th picture as a JPEG, `from=` / `to=`: a part of it). About 0.5 s a picture.
4. `python3 cut.py out cuts.txt film.mp4 --time` (the camera, the words, the hand; `--time`: seconds in the picture).

`script.txt`: what happens and when. `cuts.txt`: where the camera looks. `song.py`, `lanes.py`: the music.
A synth's WELCOME window comes once: write anything but `new` into `~/.config/<NAME>/welcome.txt`.
   T000R, HERZRASEN, DICHT and DR34MLESS for Linux: `github.com/swtdr34mz-afk/NAME/releases/download/vX/NAME-X-Linux.tar.gz`; `hub.json`: `python3 tools/hub_catalog.py index.html releases.json hub.json` in the homepage. Needs libxtst-dev, espeak-ng, scipy.
5. Homepage, YouTube and Discord get the picture only, no sound (`-an`). The homepage has it 1280 wide (`cut.py ... --w 1280 --textpx 50`, then two passes at 570k): `img/d4wn/film/song.mp4`; the names and seconds in its title bar are `CAPS` in index.html. `end.sh` makes the 1080p one with the card at the end.
