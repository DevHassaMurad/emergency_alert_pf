# LinkedIn kit

| File | What it is |
|---|---|
| `MonitorEveryPart_LinkedIn_Video.mp4` | 84-second promo video, 1080 x 1350 (4:5), H.264 + AAC: on-screen text, upbeat voice-over, energetic music |
| `MonitorEveryPart_LinkedIn_Video.srt` | Captions of the voice-over. Upload it with the video on LinkedIn (Edit video, then Captions) for viewers with sound off |
| `MonitorEveryPart_LinkedIn_Poster.png` | Poster, 2160 x 2700 (4:5), for the LinkedIn post |
| `MonitorEveryPart_LinkedIn_Poster.pdf` | Same poster as a one-page PDF (for printing) |
| `LinkedIn_post.txt` | Suggested caption with the team names and hashtags |

## Sources (`source/`)

- `video.html`: all scenes, the music (an upbeat 120 BPM track generated in the browser, so there are no copyright
  issues), and the MP4 writer. To use a song instead, put a royalty-free track next to it as `music.mp3`,
  `music.m4a` or `music.wav` (check its licence allows LinkedIn use). Open `video.html?preview=1` in Edge to watch it live.
- `poster.html`: the poster as an HTML page.
- `make_voice.ps1`: makes the voice-over clips `voice/01.wav` ... `voice/11.wav` with a built-in Windows voice (Microsoft Zira, 22% faster; offline).
- `render.mjs`: runs a page in headless Microsoft Edge and saves the result. It needs only Node.js and Edge.
- `assets/`: the Salim Habib University emblem and wordmark (from shu.edu.pk) and the setup-wizard screenshot.
  The app screenshots and logo come from `docs/manual/screens` and `docs/logo`.

## Use your own voices (recommended)

A real voice connects much better than a computer voice. Record each line of the script in
`make_voice.ps1` (one file per line, phone or Windows Sound Recorder) and save them as
`source\voice\01.m4a` ... `source\voice\11.m4a` (`.mp3` also works). Each teammate can read a part.
The video uses your recordings instead of the `.wav` files and stretches each scene to fit,
so you do not need to match any timing. Then rebuild the video and the captions (below).
If you change the words, also change that line in `NARRATION` in `video.html` so the captions match.

## Rebuild

From `docs\linkedin\source`:

```bat
:: voice-over clips (skip this when you use your own recordings)
powershell -ExecutionPolicy Bypass -File make_voice.ps1

:: video (about 1-2 minutes)
node render.mjs video.html ..\MonitorEveryPart_LinkedIn_Video.mp4

:: captions file that matches the voice-over
node render.mjs "video.html?srt=1" ..\MonitorEveryPart_LinkedIn_Video.srt

:: a sheet of still frames, to check the layout quickly
node render.mjs "video.html?stills=3,20,35,60,77" stills.png

:: poster PNG (2x) and PDF
"%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" --headless=new --hide-scrollbars --window-size=1080,1350 --force-device-scale-factor=2 --screenshot="%CD%\..\MonitorEveryPart_LinkedIn_Poster.png" "%CD%\poster.html"
"%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" --headless=new --no-pdf-header-footer --print-to-pdf="%CD%\..\MonitorEveryPart_LinkedIn_Poster.pdf" "%CD%\poster.html"
```

To change a name, ID or text, edit `TEAM` at the top of `video.html` and the team section in `poster.html`, then rebuild.
