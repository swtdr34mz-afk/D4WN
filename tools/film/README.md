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

## The clip for beginners (clip.py)
Questions and answers in big words ("NO PIANO?" "CLICK ONE."), with D4WN dancing between the scenes. Two takes of Film.cpp: `clip_a.txt` with an empty song
(IDEA), `clip_b.txt` with the film's song plus a track MY VOICE (`offkey.py` makes the voice). Delete `Documents/D4WN/idea.txt` of the film's home before take A.
`clip_plan.py` is the cut: from which beat to which, words, arrows, camera. `clip.py clip_plan.py out.mp4`, a few pictures first with `--stills folder 3.2 9`.
Her dances are unpacked clips (`$DAWN/NN.npy`, 15 pictures a second, RGB on black).
The end with P0RT4L: `portal_film.py portal_scene.py` films the released Linux P0RT4L live (python-xlib, a local copy of the homepage for its pictures, a made-up
home folder with a few plugins whose version in installed.json is one back, so that there is something to update).
One scene again: `clip_keys.txt` is "CLICK ONE." alone. Take only the tracks it needs out of song.json (a whole song is minutes of sums before the first picture; without KICK take `duck` out, too),
film with `from=` / `to=`, write that start into `tb/from`, let `ta` and `tp` point to `tb`, `clip.py ... --from 10.33333 --to 13.13333`, and put the piece into the old film with one two-pass encode.
