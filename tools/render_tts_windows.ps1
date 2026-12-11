param(
    [Parameter(Mandatory = $true)]
    [string]$OutDir,
    [int]$Rate = -1
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

Add-Type -AssemblyName System.Speech
$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer

$voices = @($synth.GetInstalledVoices() | Where-Object { $_.Enabled })
$enVoice = $voices | Where-Object { $_.VoiceInfo.Name -match 'Zira' } | Select-Object -First 1
if (-not $enVoice) {
    $enVoice = $voices | Where-Object { $_.VoiceInfo.Culture.Name -like 'en-US*' } | Select-Object -First 1
}
if (-not $enVoice) {
    $enVoice = $voices | Where-Object { $_.VoiceInfo.Culture.Name -like 'en-*' } | Select-Object -First 1
}
if (-not $enVoice) {
    throw "No enabled English SAPI5 TTS voice found."
}

$synth.SelectVoice($enVoice.VoiceInfo.Name)
$synth.Rate = $Rate
$synth.Volume = 100
Write-Host ("Using TTS voice: {0} ({1})" -f $enVoice.VoiceInfo.Name, $enVoice.VoiceInfo.Culture.Name)

$format = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(
    16000,
    [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,
    [System.Speech.AudioFormat.AudioChannel]::Mono
)

$words = [ordered]@{
    'its'       = "It's"
    'oh'        = 'oh'
    'zero'      = 'zero'
    'one'       = 'one'
    'two'       = 'two'
    'three'     = 'three'
    'four'      = 'four'
    'five'      = 'five'
    'six'       = 'six'
    'seven'     = 'seven'
    'eight'     = 'eight'
    'nine'      = 'nine'
    'ten'       = 'ten'
    'eleven'    = 'eleven'
    'twelve'    = 'twelve'
    'thirteen'  = 'thirteen'
    'fourteen'  = 'fourteen'
    'fifteen'   = 'fifteen'
    'sixteen'   = 'sixteen'
    'seventeen' = 'seventeen'
    'eighteen'  = 'eighteen'
    'nineteen'  = 'nineteen'
    'twenty'    = 'twenty'
    'thirty'    = 'thirty'
    'forty'     = 'forty'
    'fifty'     = 'fifty'
    'oclock'    = "o'clock"
    'am'        = 'A M'
    'pm'        = 'P M'
    'midnight'  = 'midnight'
    'noon'      = 'noon'
}

foreach ($entry in $words.GetEnumerator()) {
    $wavPath = Join-Path $OutDir ($entry.Key + '.wav')
    $synth.SetOutputToWaveFile($wavPath, $format)
    $synth.Speak($entry.Value)
    $synth.SetOutputToNull()
    Write-Host ("Rendered {0,-10} -> {1}" -f $entry.Key, $wavPath)
}

$synth.Dispose()
Write-Host ("Done: {0} WAV files generated." -f $words.Count)
