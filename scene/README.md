# Rooms

The rooms are built by scripts, so there's no Blender file to open. `scene.py` makes the turntable and Lamplight, and `rooms.py` adds Rainy Night and Golden Hour. `rain.py` works out where the raindrops on the window land and run.

| `SCENE` | Room |
|---|---|
| `rain` | Rainy Night |
| `gold` | Golden Hour |
| `dusk` | Lamplight |

You need [Blender](https://www.blender.org/) 5.3.

## Source files

These aren't in the repo because they're large. All are CC0. Put them in `scene/assets`:

| Folder | From |
|---|---|
| `city/city.jpg` | [City of lights](https://commons.wikimedia.org/wiki/File:City_of_lights_(Unsplash).jpg) by Luca Bravo |
| `street/street.jpg` | [Union Street](https://commons.wikimedia.org/wiki/File:Union_Street,_Park_Slope,_Brooklyn.jpg) by CityLimitsJunction |
| `book_encyclopedia_set_01`, `desk_lamp_arm_01`, `potted_plant_04` | [Poly Haven](https://polyhaven.com/models) models, 4K glTF |
| `black_painted_planks`, `velour_velvet`, `walnut_veneer_02`, `wood_table_worn` | [Poly Haven](https://polyhaven.com/textures) textures, saved as `Diffuse.jpg`, `Rough.jpg` and `nor_gl.jpg` |

## Make a picture

```bash
SCENE=rain NAME=test blender -b -P scene/draft.py -- 1100 96 0.3
```

The numbers are width, samples and exposure. The picture lands in `scene/out/test.png`.

## Export for the app

Each room needs both sizes. The second command redraws a cover in Blender and compares it with what the app would show.

```bash
SCENE=rain blender -b -P scene/export.py -- 2560 1664 128
SCENE=rain blender -b -P scene/check_export.py -- 2560 1664 128
```

Then add the place for lyrics, the misted window or the patch of light. Run it again after every export, because `export.py` writes a fresh `scene.json`:

```bash
SCENE=rain blender -b -P scene/lyrics.py -- 2560 1664 64
```

Do the same with `1920 1080`, then run `./app/build.sh`. The check is strict: Rainy Night and Golden Hour go slightly over its limits because of their soft camera glow, but look right by eye.

To update the website's pictures, run `./site/pictures.sh rain`.
