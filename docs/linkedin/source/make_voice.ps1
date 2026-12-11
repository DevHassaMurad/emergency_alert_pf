# make_voice.ps1 - creates the voice-over clips voice\01.wav ... voice\11.wav with a
# built-in Windows voice (offline: nothing is sent to the internet).
#
#   powershell -ExecutionPolicy Bypass -File make_voice.ps1            (voice: Microsoft Zira, a bit faster)
#   powershell -ExecutionPolicy Bypass -File make_voice.ps1 -Voice "Microsoft Mark" -Rate "+10%"
#
# To use your OWN voice instead: record each line below (phone or Windows Sound Recorder)
# and save it as voice\01.m4a ... voice\11.m4a. video.html prefers .m4a / .mp3 files over
# these .wav files, then picks up the new timing automatically. Re-render the video afterwards.
#
# Each line: the text that is spoken. <sub alias="..."> tells the voice how to say a word.
# The plain-text version of every line (for captions) is in NARRATION in video.html.
param([string]$Voice = "Microsoft Zira", [string]$Rate = "+22%", [string]$Pitch = "+4%")

# Short, upbeat lines: questions and exclamations make the voice sound livelier.
$lines = @(
  'Emergencies don''t wait! <break time="150ms"/> Noise doesn''t sleep! <break time="200ms"/> And neither should your control room.',
  'Phone calls. <break time="100ms"/> Paper logs. <break time="100ms"/> Endless noise complaints. <break time="200ms"/> Sound familiar? Every lost minute matters!',
  'Say hello to <sub alias="Monitor Every Part">MonitorEveryPart</sub>! <break time="150ms"/> Emergency response and noise monitoring, in one smart app.',
  'One look at the live dashboard, and you know it all: <break time="100ms"/> open requests, free units, and noisy areas. Updated every ten seconds!',
  'A call comes in? Log it in seconds! <break time="150ms"/> The app picks the right team, fire, ambulance or police, and sends it with one click.',
  'Our sensors listen day and night. <break time="150ms"/> Three violations in a row? <break time="100ms"/> Boom! A request is created automatically.',
  'Need reports? Eleven of them, ready for Excel or PDF. <break time="150ms"/> And with roles, secure logins, and a full activity log, every action is protected.',
  'Want to try it? Just share the app! <break time="100ms"/> The setup wizard does the rest in about a minute.',
  'And yes, we built it from scratch in <sub alias="C plus plus seventeen">C++17</sub>! <break time="150ms"/> No frameworks. Just clean code we can explain, line by line.',
  'We''re Hassan, Mahnoor, Mania, and Asadullah, from Salim Habib University. <break time="200ms"/> And this is <sub alias="Monitor Every Part">MonitorEveryPart</sub>!',
  'So, what should we build next? <break time="150ms"/> Drop your ideas in the comments!'
)

Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null = [Windows.Media.SpeechSynthesis.SpeechSynthesizer, Windows.Media.SpeechSynthesis, ContentType = WindowsRuntime]
$null = [Windows.Storage.Streams.DataReader, Windows.Storage.Streams, ContentType = WindowsRuntime]

# WinRT methods are asynchronous; this turns one into a normal .NET Task and waits for it.
$asTaskGeneric = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
  $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' } |
  Select-Object -First 1
function Wait-Async($operation, [Type]$resultType) {
  $task = $asTaskGeneric.MakeGenericMethod($resultType).Invoke($null, @($operation))
  $task.Wait(-1) | Out-Null
  return $task.Result
}

$synth = New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer
$chosen = [Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices | Where-Object DisplayName -eq $Voice
if (-not $chosen) { throw "Voice '$Voice' is not installed. Installed: " + (([Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices | ForEach-Object DisplayName) -join ', ') }
$synth.Voice = $chosen

$folder = Join-Path $PSScriptRoot 'voice'
New-Item -ItemType Directory -Force $folder | Out-Null
for ($i = 0; $i -lt $lines.Count; $i++) {
  $ssml = '<speak version="1.0" xmlns="http://www.w3.org/2001/10/synthesis" xml:lang="en-US">' +
          '<prosody rate="' + $Rate + '" pitch="' + $Pitch + '">' + $lines[$i] + '</prosody></speak>'
  $stream = Wait-Async ($synth.SynthesizeSsmlToStreamAsync($ssml)) ([Windows.Media.SpeechSynthesis.SpeechSynthesisStream])
  $reader = New-Object Windows.Storage.Streams.DataReader($stream.GetInputStreamAt(0))
  $size = [uint32]$stream.Size
  $null = Wait-Async ($reader.LoadAsync($size)) ([uint32])
  $bytes = New-Object byte[] $size
  $reader.ReadBytes($bytes)
  $path = Join-Path $folder ('{0:D2}.wav' -f ($i + 1))
  [IO.File]::WriteAllBytes($path, $bytes)
  # WAV header: byte rate at offset 28; the length is roughly (file size - 44) / byte rate
  $seconds = ($bytes.Length - 44) / [BitConverter]::ToUInt32($bytes, 28)
  '{0}  {1,5:N1} s' -f (Split-Path $path -Leaf), $seconds
}
