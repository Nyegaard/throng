# Throng

**A choir of simulated throats, for Windows, and as an experiment for Macs with an Apple chip. There are no recordings in it, and no filters that pretend to be a mouth: air is pushed through a throat, and what leaves the lips is the sound.**

![Throng's window: a row of glowing throats and a vowel chart](docs/throng.png)

A man and a woman lay in an MRI scanner and held their vowels. Throng fills their throats with air and works out, 144,000 times a second and in
3D, how that air moves while the tongue does. Up to 44 singers at once, each with a head of their own. That is far too much for a processor, so
it runs on the graphics card.

**[Hear it](https://nyegaard.github.io/throng/)** · **[Download](https://github.com/Nyegaard/throng/releases)**

This is an early version. On Windows it has only ever run on one graphics card, an RTX 4070. If you try it on anything else, please
[say how it went](https://github.com/Nyegaard/throng/issues), and which card or chip you have.

> **The Mac version is experimental.** One person has played it, on a Mac mini with an M4 Pro: it sounded fine, with a dropout here and there.
> No other Mac has been tried.

## What you need

- Windows 10 or 11, 64-bit, and a graphics card with DirectX 12 and shader model 6 that works on at least 32 numbers at a time: NVIDIA's and AMD's should, Intel's most likely don't. Without one Throng stays silent and says why
- or a Mac with an Apple chip (M1 or later) and macOS 13 or later. The smaller chips may not keep up with the bigger choirs: nobody has tried yet
- a music program that takes VST3 instruments (on a Mac also Audio Units), or none: `Throng.exe` and `Throng.app` play by themselves

## Try this first

- Press **Play**. It sings by itself and follows the tempo of your song.
- *One man*: drag the dot on the vowel chart and hear his tongue move.
- *Sanctus* and *Miserere*: every new chord gets the next syllable.
- *Forty-four*: hold four keys and everybody sings.
- *Overtones*: one low note, and a tongue that goes round and picks out its harmonics.
- *Giants*, for heads two and a half times too big.
- Overlap two notes and the singers slide from one to the other.

**Words** lets them sing alleluia, kyrie, sanctus, miserere nobis or dona nobis pacem, one syllable for every chord. With **Consonants** on they
use lips, tongue and nose as well. *Roll r* says how often the tongue strikes, and the choice beside Consonants whether pacem is "pasem",
"patsem" or "pachem".

For words of your own there is [Antiphon](https://github.com/Nyegaard/antiphon): Throng and its sister choir [Evensong](https://github.com/Nyegaard/evensong)
in one plugin, with one text for both.

**Save as WAV** keeps what you just played (the last minute is always there), a phrase, a loop or a single note. The file can be dragged
straight into your song, and ends up in `Documents\Throng`.

## Good to know

- **Consonants are new.** The letter begins when you press the key and the vowel follows about a sixth of a second later, as with real singers.
  Play or place the notes a little early. Weakest: letters right after a rest, his p before "oo", and her "eh", which can sound like "ah".
- **Sing ahead** is for a song that is written down. The consonants then begin before the beat and every vowel lands on it, as in a real choir. It
  costs 0.32 seconds of delay, which your music program makes up for. Switch it off to play by hand.
- **How much of the card it takes** (RTX 4070): about 40 % for sixteen singers on vowels, about 60 % for *Sanctus* and *Miserere*. If two
  of them stutter, save one as a WAV. An M4 Pro needed about 30 % and 45 % for the same in a timing test.
- It answers 16 ms late (21 ms on a Mac), and tells your music program so that it can line things up.
- The two people held nine vowels each. Everything between those is mixed from them.
- The files aren't signed, so Windows may ask before `Throng.exe` starts. On a Mac a small script in the download puts them in place: *READ ME FIRST* says how.

## How it works

Each singer is one to two thousand small boxes of air, about half a centimetre wide and laid out after the scans, on one core of the card. The
lungs push, and the vocal folds open and close along their length, one bit after the other, and let that push into the throat in puffs. The skin gives
way a little, the lips send out sound, and a second pipe leads to the nose. A consonant is never a recording either, only a movement: the lips close,
the tongue goes up, the folds open, and where the air has to squeeze through it hisses.

| Folder | What is in it |
|---|---|
| `throng` | the plugin, its engine, and the kernels that run on the card (`.hlsl`). [Letters.h](throng/Letters.h) says what the mouth does for each consonant, and when |
| `shared` | DirectX 12 and Metal, the audio stream, the window |
| `throat` | how the scans become `throng/throats.bin`, and the slow, exact original on the processor |
| `tools` | a pretend host with the checks, the engine by itself, and what turns the kernels into Metal (`tools/mac`) |
| `demos` | the scores of the samples on the page, and what plays them |

## Building it

You need Visual Studio 2022 or its Build Tools with C++, a Windows SDK (it brings the shader compiler) and CMake 3.22. JUCE 8 is downloaded for you.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel --target Throng_VST3 Throng_Standalone ThrongHost
```

Then copy the folder `build\Throng_artefacts\Release\VST3\Throng.vst3` to `C:\Program Files\Common Files\VST3`.

On a Mac you need Xcode's command line tools, CMake, `spirv-cross` (Homebrew has it) and a `dxc` that can make SPIR-V. The kernels are the same `.hlsl` files,
translated by [metal.sh](tools/mac/metal.sh). Without a `dxc`, take the folder `metal` that every [run on GitHub](https://github.com/Nyegaard/throng/actions/workflows/mac.yml) keeps, and add `-DTHRONG_METAL=<that folder>` to the first line:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel --target Throng_VST3 Throng_AU Throng_Standalone ThrongHost
```

`ThrongHost` is a pretend host that needs a graphics card. `ThrongHost extras`, `mishaps`, `state`, `wavs`, `knobs`, `typed` and `after` check the plugin, `live 10` plays in
real time and counts what came late, and `shot <folder>` takes pictures. [Host.cpp](tools/Host.cpp) lists the rest.

GitHub builds every change too, and keeps the files under [Actions](https://github.com/Nyegaard/throng/actions). Its Windows machines have no
graphics card, so there only the case without one is checked. Its Macs do have a graphics chip, and sing.

## Licence and thanks

Free software: the [GNU AGPL, version 3 or later](LICENSE), as is the open-source edition of [JUCE](https://juce.com), which it is built on.
The music you make with it is yours.

The throats are from the Dresden Vocal Tract Dataset, the measures of the nose from [CHIMERA](https://github.com/jamesondh/chimera-vocal-synth), and the
voices were set against real singers in open data sets. [NOTICE](NOTICE.md) says whose work is in it.

Made by Nyegaard, who listened and chose, and Claude, an AI by Anthropic, which wrote the code and can't hear.
