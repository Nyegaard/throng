# From two scanned heads to the choir

`throng/throats.bin` holds 81 mouths for him, 81 for her, and one for each consonant next to nine vowels. You only need this folder to make it again, or to change it.

1. Get the Dresden Vocal Tract Dataset (Birkholz and others 2020, CC0; figshare, article 11897187). It isn't in this repo.
2. Take the 22 scans of each person out of the archive. `s1` is the man and `s2` the woman, and the names are those in `shapes.py`. The meshes land in the folder you are in:

       python mesh.py <archive.zip> s1-01-bahn-tense-a s1-02-beet-tense-e ... s2-22-ehe-schwa

3. Lay them on top of each other and turn them into shapes that can be mixed (about 9 minutes; needs numpy and scipy):

       python shapes.py <folder with the meshes> shapes all

4. Mix them into the mouths on the grid of the plugin. These numbers give the file that is in the repo, byte for byte. They are explained at the top of `Bake.cpp`:

       cmake --build build --config Release --target Bake
       build\Release\Bake.exe shapes throng\throats.bin sung 0 2.6 1.0 34 26 20 0 0 0 20 20 7 7 .5

| File | What it does |
|---|---|
| `Matched.h` | the vowels as the two people said them, or more open as in singing, as blends of their scans; and the shape of the narrow place above a singer's folds |
| `Letters.h` | what tongue and lips do for each consonant, and how loud and bright its hiss is |
| `Throat.h`, `Say.cpp` | the slow and exact original of the plugin, on the processor. `Say.exe <shapes> <folder> <scene>` sings into WAV files; the scenes are at the end of `Say.cpp` |
| `Rings.cpp` | what a throat does to a click: its resonances without any folds |
| `between.py` | checks that the way out stays open between any two vowels |
| `look.py`, `ticks.py` | measure a WAV: pitch, resonances, noise, clicks |
