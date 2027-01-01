# Serpents and titans

Use the seven **Elder** serpentine rigs and three **Crest** bipedal titan rigs for foreground review. The ten unsuffixed builds and the seven earlier Crest serpents show the development passes. Do not spawn the entire family at once in gameplay.

## Design and source

These meshes were built for the Light Blade portraits with Python, NumPy and Pillow. They use the local `../diremaw.py` loft and GLB serialization helpers. All geometry, patterns, maps, poses and animation in this kit are generated locally. The reference paintings guided proportion, materials, color and pose. No painting is projected on the meshes. The glTF files have metre units, Y up and positive Z forward.

The snake body sweeps cross-sections along a curve sampled by arc length. Its scutes have distinct raised keels, staggered rows, a ventral band and color variation. The Elder pass changes the coil shapes, adds cranial shields, adjusts eyes, fangs, brows and cheek transitions, and varies the pigment and silhouette. The dragon has a separate pair of auxiliary arms. The Bronze Tree Constrictor includes a bark support weighted to root. This is a stationary encounter asset. The python and viper have forked tongues.

The winged demon has a skin membrane and supporting fingers. The horned demon has a jointed tail, and the ram chimera has a separate snake bone. The serpent at the waist follows its bone without independent bite mechanics. Crest adds more facial tissue, spurs, teeth variation, a secondary mane and asymmetric stance. Bone and hide wear use the optional project detail material applied in Unreal.

## Rebuilding

Run these commands from this directory in a disposable checkout using Python 3.13. The scripts write new GLBs in place. The rebuild order matters because the action baker extends the previous exports.

1. `python build.py` builds the comparison models.
2. `python crest.py` and `python titans.py` create the revised bodies and animation rigs.
3. `python actions.py` adds six motions to each Crest export.
4. `python elder.py` creates the final seven serpent exports including their extra motion tracks.
5. `python verify.py` checks all 27 GLBs including bind matrices, triangle indices, finite attributes, skin weights and quaternion tracks.

The mesh, welded appearance, jaw, claws and horn clearance should be evaluated in motion. Separate interlocking surfaces can overlap in extreme poses. Stock rigs are independent of the game skeleton. Serpents have 26 sequential body joints. Survey and Strike are supplemented by Ripple and Coil for serpents, Walk and Run for the bipeds, and Lunge, Bite, Stagger and Fall. These are in-place motion studies. Sliding, twisting, claw contact and the final fall pose need gameplay testing. Coil and Ripple are stationary, with no locomotion or path constraints. No collision, AI or combat changes are made. Budget a lower-detail replacement before using these models in crowds.

## WyrmIV

Use the ten WyrmIV exports for this review. Run `python iv.py` in this directory with the earlier dependencies plus SciPy and scikit-image (tested with Python 3.13, SciPy 1.18.1 and scikit-image 0.26.0). Then run `python verify.py` to inspect all 37 files. The generator reuses the earlier body and action providers. Earlier exports remain available for comparison.

The seven reptile heads use a continuous triangulated surface with recessed nostrils, labial shields, raised cheeks and separate eye detail. The three upright creatures have new facial volumes and connected muscle surfaces with blended skin weights. Check the mouth corners and plates in Bite, the shoulders in Lunge and ground contact in Fall. The eyes and fangs are separate parts. The faces still share a recognizable construction and need more individual sculpting.

### Differences visible in the UE 5.9 captures

| Portrait | Next sculpt correction |
|---|---|
| Golden Rootcoil | The forehead is too high and the cheek fins stick out. Lower the bridge and sweep the crown into the neck. |
| Mottled Lantern Python | The brow is too heavy for the narrow portrait head. Flatten the jaw, darken the saddle pattern and reduce the exposed teeth. |
| Horned Rootcoil | The horns stand vertically above a blunt nose. Sweep them back, lift the throat and break up the cool green with olive and earth tones. |
| Obsidian Rootcoil | The navy cheek fans obscure the charcoal silhouette. Narrow the snout, lengthen the rear crest and separate the traveling coils. |
| Bronze Tree Constrictor | The thick cheek spikes compete with the trunk. Replace them with low overlapping scales and seat more of the neck against bark. |
| Emerald Viper | The lime throat is too uniform. Vary the scale edges with yellow olive and widen the jaw hinge relative to the tapered nose. |
| Demon | The face fills too much of the shoulder line. Reduce the upper jaw, broaden the wing span and thin the torn membrane edges. |
| Dragon | The head still reads as a snake with fins. Extend the brow ridges, turn the horns back and separate the long claws in the silhouette. |
| Horned Demon | The muzzle resembles the winged demon. Open the nasal plane and make the temple horns longer and less symmetrical. |
| Ram Chimera | The curls are smooth and thick. Carve transverse growth rings, vary the mane length and turn the secondary head outward. |

## WyrmV

Use the ten WyrmV files for current review. Run `python v.py` in this directory using the IV dependencies and run `python verify.py` afterward. Older generators remain part of the source. Do not remove them.

The python and bronze constrictor have lower skulls, the viper has broader venom glands, and the horned serpent and dragon have raised nasal ridges. Interlocking cranial shields, eye stripes and paler cheek lines break up the surface. Check the brow shields at grazing angles, the transition to the unmodified lower jaw, and contact with the coils. The winged demon has a taller temple and the horned demon has a divided brow and flared nostrils. The ram has a heavier muzzle and a stepped brow. Their skin has additional pigment variation. Inspect the eye sockets during the bite. All ten reuse the earlier motion sets. The face details are fixed to the head and do not provide independent facial animation.

## WyrmVI

Use the ten VI models for integration review. Run `python vi.py` with the IV dependencies and then `python verify.py`. The VI generator changes each reptile's scale markings and adds orbital folds, recessed nostrils, dark pits and lower eyelid highlights. The dragon, obsidian and golden variants have different brow relief. The titans have individual cheekbones, nasal planes and creases. Check mouth corners, horn clearance, lateral folds and eye placement in motion. The skull and fang proportions remain stylized. The earlier build instructions describe historical exports. Only IV through VI are included for current review.
