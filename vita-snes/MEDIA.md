# EarthBound test media

The project owner confirmed ownership of sound/menu-music.mp3, all effects
in sound/, and video/earthbound-intro.mp4, and authorized conversion, use
and packaging in this project and its test VPK. These assets retain their
author's rights. They are not relicensed under dependency licenses.

Run bash vita-snes/prepare_media.sh; build-wide-research.sh calls it.
The output is build-earthbound-wide/media. VPK playback reads app0:media.
Menu audio is stereo signed 16-bit little-endian PCM at 48 kHz.
menu-music.mp3 becomes menutheme.pcm; yes.mp3 becomes yes.pcm and confirm.pcm;
no.mp3 becomes no.pcm; pause.mp3 becomes pause.pcm. Navigation uses yes at
60% effect gain, confirmation uses yes at full effect gain; cancellation
uses no and opening uses pause. Closing retains the existing 200 ms fade.
Music and effects honor their own switches and volume controls; the mixer
saturates output. It plays one ordinary effect at a time.

The intro is reencoded as H.264 Baseline level 3.1 YUV420p, 960x544 at
30 fps with aspect-preserving fit and padding, AAC-LC stereo 48 kHz, MP4
faststart. EarthBound reuses Mother 3 AVPlayer decoding, buffer ownership,
Cross/Start skipping and interrupted-playback recovery, before core/audio
startup. System > Startup Intro disables it. Decoder status persists in
earthbound.log. Hardware decoding, loudness and skip timing need Vita tests.

00.09 keeps native rendering and saves unchanged. Menu animation time is
excluded from the wide slide, and a stalled frame advances it at most
50 ms. Touch taps allow 48 pixels of movement, each at most 400 ms, with
second contact within 400 ms of first release, anywhere in the same zone.
Both contacts must lift validly; leaving a zone, a longer swipe, multiple
fingers or finger substitution rejects the gesture. Layout storage is unchanged.

Press L + R + Square together during gameplay, then release all three.
The chord consumes game input until release. Individually held buttons keep
their normal SNES mappings; inputs held before the chord can already have
reached the game. Right-stick left + Square toggles guides. Display Square
and assigned touch actions still toggle the same saved preference.
