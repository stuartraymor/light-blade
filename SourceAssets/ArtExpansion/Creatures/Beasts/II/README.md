# Beast II

Eleven optional high-density revisions based on first-pass Menagerie captures and the corresponding individual portraits. Preserve first-generation files for comparison. Running `python II/build.py MoorlandBull` from Beasts writes SK_MoorlandBullBeastII.glb in Beasts. Substitute the other names as needed. The same Python, NumPy and Pillow dependencies apply. Run `python verify.py` from Beasts to check both generations.

| Name | Triangles | Joints | Main change |
|---|---:|---:|---|
| MoorlandBull | 303672 | 30 | Lower stance, broader shoulders, nasal pad and cloven hoof |
| ThornbackCat | 256792 | 35 | Curled tail, exposed teeth, stronger striping |
| BriarBoar | 311472 | 30 | Brow armor and sculpted nasal folds |
| HornedToad | 229404 | 23 | Smaller amber eyes, integrated lip, raised chest and tympanic nodules |
| IronhideMonitor | 254096 | 35 | Dorsal facial plates, raised shoulders, finer tooth rows |
| BrambleHound | 313608 | 35 | Dark cheek fringe, armored hairline and curled tail |
| AshenRidgeback | 274768 | 30 | Shorter face, reduced gape and filled gums |
| SkullHound | 117656 | 30 | Exposed temporal bone, new sockets and snout ridges |
| CoalWhelp | 275864 | 35 | Short horns, fuller forehead pelt and curled tail |
| OssuaryHound | 128216 | 30 | Orbital arches, nasal cavity detail and tendon relief |
| SkullCrawler | 119800 | 30 | Pale irises, face ridges and wrist anatomy |

The six embedded actions per creature use the revised reference pose, including longer tail chains on four rigs. Keep each revision with its own skeleton. The toad's lip and throat remain on the head during the hop. Inspect intersections in motion, in particular gums and cheek folds in wide attacks, and review hair overdraw and triangle density before scaling up encounters. These versions have passed structural validation. Their source was reviewed via local triangle previews, with final engine presentation handled separately.


## Wolf Demon hero

Build with `python II/wolf.py` from Beasts. SK_WolfDemonBeastII.glb uses SK_WolfDemonBeast.glb as its source. The original project's 34 joints and nine clips are preserved, with an additional 0.132 radian gape on animated jaw rotations. 698946 triangles and roughly 89 MB. The 38 tooth islands have individual sockets, varied length and staining, chipped incisors and staggered canines. The cheeks blend out to the jaw. Changes include recessed throat geometry, tongue lobes, radial muzzle folds, asymmetric scars sampled on the hide, chin fringe, tapered locks, whiskers and articulated cuticles. Keep material suffixes, vertex colors and iris texture. Verify new mouth geometry through the full motion in engine, especially at the closed bite. This remains a high-detail source with no runtime LOD set.
