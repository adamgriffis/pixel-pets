<p align="center">
  <img src="assets/logo.jpg" alt="Pixel Pets logo" width="180">
</p>

# Credits

Pixel Pets is a father-and-son project.

## Justus Dütscher (10 years old)

The pet's chief designer, product owner and head of QA.

Justus brought the ideas — what the pet should *feel* like, how it should react when you poke it on the cheek vs. the forehead, which mini-games belong in which scene, what kind of treats Pip should throw, what the moods should look like. He tested every build until it was right, picked the visuals that stayed and the ones that got thrown out, and made the kid-experience calls (is it too easy? too loud? too dim at night?) that would have been impossible to make from an adult's perspective.

If the pet feels alive, that's Justus.

## Marcel Dütscher (Dad)

The translator and technical wingman.

My job was to take Justus's ideas — usually delivered at high speed, often half-acted-out, occasionally mid-snack — and turn them into briefs the AI could execute. Plus the bits that don't fit on a kid's whiteboard: hardware quirks, partition tables, ESP-NOW packet layouts, the occasional debugging session.

The first beta was finished on a Sunday afternoon, sitting next to Justus on the sofa. The boring polish (CI, partition tables, NVS migrations, README rewrites) was Papa's work in the evenings.

## The AI

Every line of firmware in this project was written by AI assistants — primarily **Claude** (Anthropic) — under our direction. We supplied the goals, the design constraints and the running commentary; the AI did the actual typing.

Each commit is co-authored with the model that wrote it. Run

```bash
git log --format="%an %ae" | sort -u
```

to see the breakdown.

## Animal album photos

The album photos in `packs/animals/photos/` come from Wikimedia Commons. The dinosaurs are extinct, so their photos show museum fossil skeletons. Each one is cropped to 200x150 and lightly sharpened. The crops are shared under the same licence as the original photo. The device shows each photo's author and licence on its album card.

| Species | Photo | Author | Licence |
|---|---|---|---|
| gray_wolf | [Eurasian wolf 2](https://commons.wikimedia.org/wiki/File:Eurasian_wolf_2.jpg) | Mas3cf | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) |
| red_wolf | [Red wolf](https://commons.wikimedia.org/wiki/File:Red_wolf_(4531335218).jpg) | LaggedOnUser (via Flickr) | [CC BY-SA 2.0](https://creativecommons.org/licenses/by-sa/2.0/) |
| arctic_wolf | [Arctic Wolf in Aulavik National Park 04 (cropped)](https://commons.wikimedia.org/wiki/File:Arctic_Wolf_in_Aulavik_National_Park_04_(cropped).jpg) | Stephan Sprinz | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) |
| leafcutter_ant | [Atta cephalotes (leaf-cutter ants), Wilhelma Zoo](https://commons.wikimedia.org/wiki/File:Atta_cephalotes-pjt.jpg) | Pjt56 | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) |
| garden_ant | [Black Garden Ant tending Citrus Mealybug](https://commons.wikimedia.org/wiki/File:Black_Garden_Ant_tending_Citrus_Mealybug_(16063538972).jpg) | Katja Schulz | [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/) |
| bearded_dragon | [Bartagame (fcm)](https://commons.wikimedia.org/wiki/File:Bartagame_(fcm).jpg) | Frank C. Müller | [CC BY-SA 2.5](https://creativecommons.org/licenses/by-sa/2.5/) |
| bufflehead_duck | [Bufflehead (male)](https://commons.wikimedia.org/wiki/File:Bufflehead_(male)_(16255698348).jpg) | Don Faulkner | [CC BY-SA 2.0](https://creativecommons.org/licenses/by-sa/2.0/) |
| prairie_dog | [Prairie dog Theodore Roosevelt NP ND1](https://commons.wikimedia.org/wiki/File:Prairie_dog_Theodore_Roosevelt_NP_ND1.jpg) | Acroterion | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) |
| triceratops | [Triceratops skeleton - Ulster Museum 1](https://commons.wikimedia.org/wiki/File:Triceratops_skeleton_-_Ulster_Museum_1.JPG) | Bazonka | [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/) |
| velociraptor | [Velociraptor Wyoming Dinosaur Center](https://commons.wikimedia.org/wiki/File:Velociraptor_Wyoming_Dinosaur_Center.jpg) | Ben Townsend from Blacksburg, Virginia (via Flickr) | [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/) |
| brachiosaurus | [FMNH Brachiosaurus](https://commons.wikimedia.org/wiki/File:FMNH_Brachiosaurus.JPG) | AStrangerintheAlps | [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/) |

## In-app credits

The pet itself shows a credits screen via **Settings → Credits**. It mirrors this file but in the kid's tone — what the pet thinks of its makers, basically.

## Third-party software

Pixel Pets is MIT-licensed (see [`LICENSE`](LICENSE)). Binaries built from the `cores3` / `core2` / `visu` envs link the GPL-3.0 [`schreibfaul1/ESP32-audioI2S`](https://github.com/schreibfaul1/ESP32-audioI2S) for web radio decoding, so distributed binaries inherit GPL-3.0 obligations. The `pip` env stays MIT all the way through.
