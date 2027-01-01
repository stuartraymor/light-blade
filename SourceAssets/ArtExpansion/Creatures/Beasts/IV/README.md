# Beast IV

These twelve original skinned studies follow the individual portraits mapped in ../README.md. They were developed against the previous Menagerie full-body and face captures. Previous GLBs remain separate. The twelve IV exports occupy 350,196,880 bytes together. Each GLB embeds its animation tracks and textures.

## Rebuilding

Use Python 3 with NumPy and Pillow. From the parent Beasts directory run `python IV/build.py ThornbackCat`, substituting the desired quadruped stem below. Run `python IV/wolf.py` for Wolf Demon, which reads the previous SK_WolfDemonBeastII.glb directly. Outputs are written in Beasts. Run `python verify.py` to validate all source generations.

| Subject | Triangles | Joints | Clips |
|---|---:|---:|---:|
| AshenRidgeback | 333968 | 30 | 6 |
| BrambleHound | 356612 | 35 | 6 |
| BriarBoar | 377264 | 30 | 6 |
| CoalWhelp | 339436 | 35 | 6 |
| HornedToad | 267964 | 23 | 6 |
| IronhideMonitor | 344772 | 35 | 6 |
| MoorlandBull | 380308 | 30 | 6 |
| OssuaryHound | 228956 | 30 | 6 |
| SkullCrawler | 205760 | 30 | 6 |
| SkullHound | 209580 | 30 | 6 |
| ThornbackCat | 319592 | 35 | 6 |
| WolfDemon | 863958 | 34 | 9 |

## Sculpt and material decisions

The previous assembly left projecting nasal bars, exposed eyeballs and segmented limbs in close-ups. surface.py extracts continuous geometry from signed distance fields using one vertex for each grid cell that has an interior and exterior corner. heads.py combines the cranium, cheekbone, muzzle, orbital ridge and nasal pad, then cuts actual sockets and nostrils. Species profiles change the length, breadth, socket position, angle and jaw opening. Individual lids wrap the cornea. The mobile mandible uses its own continuous shape except on the toad, where the oral crease stays on the head. limbs.py blends muscle, tendon and joint volumes into each leg and calculates skin weights along the limb. Paws, defenses, teeth, ears and some tissue details remain separate meshes.

Wolf Demon retains the existing bipedal animation set. wolf.py reforms the chin and jawline, pulls back exposed gum tubes, refines lid tension, reshapes the ears, tapers crest clumps, adds guard hairs rooted on the skinned surface and changes the outer arm silhouette. The model is 103,131,672 bytes and should be budgeted separately for close shots.

Keep COLOR_0 in linear space and multiply it into base color, preserve the eye texture and treat hair as two-sided. Rebuild the quadrupeds with their own embedded animations. No downloaded mesh, motion or texture assets were used.

## Review limits

Local mesh previews were checked after sculpting. Validation covers GLB structure, bounds on indices, unit normals, joint indexing and weights, finite values and rotation and timing consistency. The static Unreal review below covers the full body and face of every IV asset. Motion still needs a separate check. Assess the bite at minimum and maximum gape, limb and socket transitions at oblique angles, toe contact, skin intersections, groom overdraw and lower LOD needs before gameplay deployment. The muscle blends and field details are authored approximations, and the body and jaw still use separate skinned surfaces.

## Unreal portrait comparison

For each row, compare the individual portrait mapped in [the roster](../README.md) with both [Menagerie captures](../../../Documentation/Captures/Menagerie) named `SK_<Subject>BeastIV.png` and `SK_<Subject>BeastIV_Face.png`. Poses, lens angles and illumination differ. The observations below describe visible shape differences in those frames. The proposed fixes are follow-up work.

| Subject | Difference visible in Unreal | First sculpt change to make |
|---|---|---|
| AshenRidgeback | A dense gray ruff blankets the whole shoulder. The portrait exposes ribs below a narrow crest on a lean torso. | Confine the long guard hairs to the spine and carve the lateral rib contours into the skin below it. |
| BrambleHound | The tail curls as in the portrait, but the forepaws look short and flat. The portrait has an elevated wrist and spreading, hooked toes. | Rebuild the forefoot around an angled wrist with distinct knuckles and curved claws that meet the ground. |
| BriarBoar | The tusks frame a large red snout, while the portrait carries an angular shield from the brow down the nasal bridge. Most of the visible armor in Unreal sits farther back. | Extend the forehead armor into a tapered nasal plate with overlapping edges around the eye sockets. |
| CoalWhelp | The ears dominate the silhouette and the two horns barely clear the crown. The portrait has taller, ridged horns curving back from the forehead. | Move the horn roots forward and lengthen the swept, ridged shafts so each tip separates from its ear. |
| HornedToad | Two pointed plates obscure the mouth, creating a beak-like upper lip. The portrait has a wide, uninterrupted downturned mouth above the throat. | End the crown plates behind the nostrils and sculpt a continuous lip crease across the cheeks. |
| IronhideMonitor | The body and tail show rounded nodules. The portrait has ordered rows of overlapping, pointed armor along the back, sides and tail. | Replace the largest nodules with shingled scutes that narrow and rotate with the tail. |
| MoorlandBull | The horns are prominent, but the long black nose and projecting chin leave a canine profile. The portrait has a steep forehead and compact, heavily folded muzzle. | Shorten the nasal bridge and carry its width down into a blunt nasal pad with deep lateral nostrils. |
| OssuaryHound | The broad pale shoulder shell merges visually with a solid rib band. The portrait separates a thin triangular scapula from open ribs and exposed tissue. | Rebuild the shoulder blade with a narrower lower tip and a recessed plane separating it from the first rib. |
| SkullCrawler | The wide stance is visible, but the forelimbs end in thick paws. The portrait plants long, individually bent fingers well ahead of the wrists. | Lengthen and separate the front digits, adding a distinct bend at each knuckle before the hooked tips. |
| SkullHound | The tail is smooth and thick past the rump. The portrait shows separate vertebrae and small spurs almost to the tip. | Build a tapering chain of exposed vertebrae around the tail bones with visible gaps between the processes. |
| ThornbackCat | Green slit eyes and whiskers carry through, but the dark nose projects beyond a long muzzle. The portrait shows a short triangular nose between pronounced whisker pads. | Shorten the front of the maxilla and shape two rounded whisker pads around a recessed triangular nose. |
| WolfDemon | The outer arm spines read clearly. Thick dark fur hides the shoulder, chest and thigh planes that are exposed and scarred in the portrait. | Thin the fur over the deltoids, pectorals and upper thighs, keeping the longer mantle along the neck and back. |
