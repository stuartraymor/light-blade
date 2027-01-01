# Colony creature studies

This directory contains 70 GLBs for 14 [individual portraits](../../../../Reference%20Art/Monsters/Individual%20Portraits/Gallery.html). Use **ColonyV** for all 14 creatures. Revisions are alternatives for the same subjects. The [first](Bind.png), [second](BindII.png) and [fourth](BindIV.png) contact sheets are CPU projections of the exported bind poses using vertex color and flat lighting. Each subject is framed independently. They omit material textures, perspective and animation.


## ColonyV

Run `python fifth.py` in this directory with NumPy and Pillow installed. Supply names such as `python fifth.py SporeCrawler OrbSpider` to rebuild selected subjects only. The script adapts the fourth revision in memory. Keep its source files together and unchanged for reproducible rebuilds. Only ColonyV files are written. Run `python fifth.py --check` for structural validation and skinned floor tests. Earlier triangle counts and review notes below apply to their named revisions.

The individual comparisons from the fourth pass guided these changes. This set adds procedural pore clusters to the surface maps, with more directional grain on wood. All 56 motions passed structural checks. At exported keys the lowest skinned points stayed 0.06 to 0.71 cm above the plane across the roster. Test intermediate poses, foot sliding, camera-distance readability and collisions with nearby geometry in gameplay. These remain high-detail studies.

| Subject | V triangles | Change to inspect |
|---|---:|---|
| GiantCentipede | 242,660 | Longer outer pincers leave a gap around a recessed oral disc and radial teeth. |
| PearlbackLarva | 135,604 | Taller individual sacs sit inside overlapping segmented rims. |
| FungalProwler | 187,732 | Long hooked digits extend past the muzzle on the forward limbs. |
| SporeCrawler | 196,782 | A taller, narrower mouth has thinner teeth staggered along both rows. |
| RootSpriggan | 154,226 | Branching crown twigs vary in depth and reach on either side. |
| TimberGolem | 188,190 | A longer diagonal club carries its weight farther forward. Check knee clearance throughout Slam. |
| CrownSpider | 164,828 | Three overlapping curved plates connect each side of the brow to the horns. |
| OrbSpider | 108,584 | Spaced tapered spurs follow the abdomen backward. |
| StalkingSpider | 188,454 | Tawny tapered guard hairs sweep over the upper shins. |
| MossSpiderling | 147,384 | Olivine moss clumps grow above the eye row. |
| MireWidow | 155,814 | Alternating flattened scutes follow each shin. |
| LanternSpider | 163,404 | Foreleg hooks and shorter bristles break up the leg contours. |
| MoonlitSpider | 147,126 | A broader forehead carries a staggered array of inset lenses. |
| SpikedSpider | 158,934 | Tall hooked dorsal spurs taper toward the rear. |

## Earlier versions

| Name between SK_ and Colony | Portrait folder | Joints | First triangles | II and III triangles | IV triangles | Main features |
|---|---|---:|---:|---:|---:|---|
| GiantCentipede | Crawlers | 93 | 103,888 | 191,412 | 238,824 | 17 articulated segments, separate knee joints, paired pincers and antennae |
| PearlbackLarva | Encounters | 25 | 32,896 | 93,736 | 120,204 | Seven segments, green dorsal sacs, short pointed legs |
| FungalProwler | Dusk | 29 | 63,628 | 140,932 | 186,220 | Four moving tendrils, bracket shelves, hooked tail |
| SporeCrawler | Woodland | 31 | 64,640 | 145,058 | 196,782 | Six moving tendrils, broad tooth ring, high dorsal spines |
| RootSpriggan | Woodland | 14 | 50,366 | 112,290 | 148,706 | Narrow shoulders, root fingers, hanging moss |
| TimberGolem | Woodland | 14 | 57,522 | 158,220 | 188,190 | Heavy trunk, shoulder splinters, attached club |
| CrownSpider | Crawlers | 23 | 70,462 | 161,954 | 162,308 | Paired crown horns, armored legs and egg clusters |
| OrbSpider | Crawlers | 23 | 51,872 | 112,452 | 105,224 | Pale spotted abdomen, long limbs and venom strands |
| StalkingSpider | Crawlers | 23 | 83,120 | 160,584 | 134,694 | Low stance and brown bristles |
| MossSpiderling | Encounters | 23 | 84,240 | 161,704 | 136,884 | Smallest spider, moss tufts and amber eyes |
| MireWidow | Encounters | 23 | 71,864 | 151,064 | 144,198 | Thorn lattice across green abdomen |
| LanternSpider | Lantern Road | 23 | 75,910 | 153,374 | 129,804 | Rust bristles, dark shell and long legs |
| MoonlitSpider | Moonlit | 23 | 56,464 | 147,956 | 147,126 | Pale eyes and ivory ridges on charcoal plates |
| SpikedSpider | Whisperfang | 23 | 65,942 | 157,434 | 155,574 | Crimson plates, swept spines, pointed knees |

## Use and rebuild

Models use metres, Y up and +Z forward. Each GLB includes one skeleton, four in-place motion studies, vertex colors and 1024-square albedo, normal and packed occlusion/roughness/metallic PNGs. Keep vertex colors multiplied into base color. The first pass has bright emissive eyes on most creatures. The second uses modeled pupils and reflections without an emissive channel. It adds ridged leg armor, overlapping plates, irregular tooth spacing, folded gums, bark fibers and other species-specific geometry.

Run these commands from this directory in a working copy with Python, NumPy and Pillow. The build commands replace the corresponding GLB. Substitute any first-column name to rebuild another animal.

```sh
python build.py CrownSpider
python build.py CrownSpider --second
python build.py GiantCentipede --third
python build.py CrownSpider --fourth
python verify.py
python ground.py --fourth --full
python review.py
python review.py --second
python review.py --fourth
```

The project Pack generator supplied the starting sweep geometry and GLB writer. build.py defines skeletons, action tracks and segmented creatures. forms.py contains the fungal creatures, trees and spiders. refine.py adds the second pass. write.py generates textures and serializes the skinned mesh. The portraits guide the designs, and no reference pixels are embedded. verify.py checks headers, finite values, indices, nonzero triangle areas, normals, skin weights, bind translations, texture dimensions, key order, loop endpoints and rotation lengths.

## Fourth revision

The ColonyIII Unreal captures showed similar eyes and mouth shapes on all eight spiders, symmetrical rows of blunt teeth on the fungal creatures, and smooth surfaces on the segmented heads. sculpt.py rebuilds the paired mouthparts and median eye spacing, adds curved tapered bristles, irregularly staggered fangs, maxillae, layered bark brows, drooping moss and a 16-direction vertex occlusion pass. The orb spider now has mottled color directly on the shell. The larger and smaller fungal mouths use different proportions. The four material suffixes are _wet, _bone, _hide and _hair.

All 14 ColonyIV models together occupy 204,197,416 bytes. All 56 clips passed the full flat-plane key check. Minimum vertex heights ranged from 0.06 to 0.71 cm. The Moss Spiderling stance was raised after its new fangs dipped below the plane during Strike. Preserve the versioned asset names when comparing earlier skeletal meshes. These variants include dense geometric filaments and can be expensive at distance.

## Motion and limitations

Watch, Stride, Strike or Slam, and Recoil are procedural tests. Inspect foot sliding, floor contact during body waves and overlap of shell, fang, club and root sections before using them in gameplay. Mesh parts intersect at joints. The different versions are independent skeletal assets. No automatic LOD transitions, combat events, root motion or runtime performance tests are included.

## Contact corrections

Use --third to rebuild the corrected animation set for any creature. ColonyIII retains the ColonyII triangle counts and joints. contact.py replaces accumulating spinal pitch with a lateral wave, changes leg swing axes and limits thorax sway. The larva also has a raised head attachment. A separate solver uses the lowest skinned root tips to set hip roll throughout the trees' stance and swing phases. The original ColonyII animations remain in their own files for comparison.

The full ground check applies the skinned transforms to every vertex at every animation key. All 56 ColonyIII clips passed. Minimum Y was 0.07 to 0.28 cm across the eight spiders, 0.20 cm for both trees, 0.26 cm for GiantCentipede, 0.18 cm for PearlbackLarva, 0.48 cm for FungalProwler and 0.71 cm for SporeCrawler. This checks source keys on a flat plane. It does not test interpolated frames or engine retargeting. Ground output after each clip name gives the minimum Y of the lowest bind-pose points, then the greatest cumulative horizontal travel of any such point within 1.3 cm of the floor. Both measures use centimetres. In-place Stride deliberately moves feet along the ground and requires matching character velocity.

The first and second versions can penetrate the floor during animations. In particular the sampled low points of the eight ColonyII spiders can dip 8.5 to 38.5 cm below the ground in Stride, while Watch stays clear. Use python ground.py --preview to evaluate the alternate track correction in memory.

## ColonyIV portrait comparison

Open the creature name for its target portrait. The review links identify the images used for each comparison. All 14 comparisons use full-body and face captures from Unreal.

| Target | Review | Observed difference | First sculpt change |
|---|---|---|---|
| [GiantCentipede](../../../../Reference%20Art/Monsters/Individual%20Portraits/Crawlers/GiantCentipede.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_GiantCentipedeColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_GiantCentipedeColonyIV_Face.png) | The head sits close to the first walking legs. In the portrait, the long pincers frame a large opening beneath the lifted head. | Lengthen the curved pincers and spread their tips to leave the mouth visible between them. |
| [PearlbackLarva](../../../../Reference%20Art/Monsters/Individual%20Portraits/Encounters/Pearlback%20Larva.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_PearlbackLarvaColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_PearlbackLarvaColonyIV_Face.png) | Narrow dark strips cross a continuous bright green hump. The portrait shows separate rounded sacs cupped by thick shell rims. | Sculpt an overlapping raised rim around each sac and recess the joins. |
| [FungalProwler](../../../../Reference%20Art/Monsters/Individual%20Portraits/Dusk/FungalProwler.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_FungalProwlerColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_FungalProwlerColonyIV_Face.png) | The forelegs are thick, nearly cylindrical supports with short claws. The portrait shows long jointed forearms reaching past the mouth. | Lengthen and taper the front digits into widely spread hooks that anchor the lunge. |
| [SporeCrawler](../../../../Reference%20Art/Monsters/Individual%20Portraits/Woodland/Spore%20Crawler.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_SporeCrawlerColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_SporeCrawlerColonyIV_Face.png) | The muzzle reads as a compact round opening ringed by uniform hooks. The portrait has a taller, stretched gape with long needle teeth. | Pull the lower jaw down into an oval and stagger the lengths of the exposed inner teeth. |
| [RootSpriggan](../../../../Reference%20Art/Monsters/Individual%20Portraits/Woodland/Root%20Spriggan.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_RootSprigganColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_RootSprigganColonyIV_Face.png) | The head ends in stout straight spikes. In the portrait a thin, forked crown spreads outward into the branches above the shoulders. | Split the outer crown spikes into asymmetrical tapering twigs. |
| [TimberGolem](../../../../Reference%20Art/Monsters/Individual%20Portraits/Woodland/Timber%20Golem.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_TimberGolemColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_TimberGolemColonyIV_Face.png) | The club head sits close to the shin. The portrait shows a longer diagonal handle and a large split log head clear of the leg. | Extend the handle across the body and offset the weighted head forward to clear the knee. |
| [CrownSpider](../../../../Reference%20Art/Monsters/Individual%20Portraits/Crawlers/CrownSpider.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_CrownSpiderColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_CrownSpiderColonyIV_Face.png) | The large round brow projects ahead of two short pale horns. The portrait has a continuous ridged wedge rising to long swept horns. | Extend the horn roots forward into overlapping forehead plates and curve the tips back. |
| [OrbSpider](../../../../Reference%20Art/Monsters/Individual%20Portraits/Crawlers/OrbSpider.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_OrbSpiderColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_OrbSpiderColonyIV_Face.png) | The pale abdomen has small, round raised spots. The portrait shows large irregular patches and sharp projections along its outline. | Replace the round bumps with sparse, backward-pointing abdominal spurs. |
| [StalkingSpider](../../../../Reference%20Art/Monsters/Individual%20Portraits/Crawlers/StalkingSpider.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_StalkingSpiderColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_StalkingSpiderColonyIV_Face.png) | The back has a dense fringe, but the smooth outer thighs and high rounded knees interrupt the shaggy silhouette in the portrait. | Carry tapered groups of tawny guard hairs over the knee and along the upper shin. |
| [MossSpiderling](../../../../Reference%20Art/Monsters/Individual%20Portraits/Encounters/Moss%20Spiderling.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_MossSpiderlingColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_MossSpiderlingColonyIV_Face.png) | The mossy back ends abruptly at a smooth green brow. The portrait carries a fine coat over the head. | Extend short moss strands across the forehead in clumps that part around the eyes. |
| [MireWidow](../../../../Reference%20Art/Monsters/Individual%20Portraits/Encounters/Mire%20Widow.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_MireWidowColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_MireWidowColonyIV_Face.png) | The thorn lattice is visible on the abdomen. The narrow green shins lose the layered barbs that dominate the portrait. | Build offset rows of hooked, leaf-shaped scutes around the outer shins. |
| [LanternSpider](../../../../Reference%20Art/Monsters/Individual%20Portraits/Lantern%20Road/Lantern%20Spider.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_LanternSpiderColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_LanternSpiderColonyIV_Face.png) | The orange eye pair reads clearly, but the front legs are smooth shafts with blunt knee caps. The portrait has a ragged, backlit fringe. | Break the front leg edges with swept spines and shorter uneven bristles around each hinge. |
| [MoonlitSpider](../../../../Reference%20Art/Monsters/Individual%20Portraits/Moonlit/MoonlitSpider.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_MoonlitSpiderColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_MoonlitSpiderColonyIV_Face.png) | The two central eyes dominate the small face. In the portrait, pale eyes are spread across a broad, low armored dome. | Broaden the forehead and seat the smaller lenses in staggered sockets across it. |
| [SpikedSpider](../../../../Reference%20Art/Monsters/Individual%20Portraits/Whisperfang/Spiked%20Spider.png) | [Unreal](../../Documentation/Captures/Menagerie/SK_SpikedSpiderColonyIV.png) / [Face](../../Documentation/Captures/Menagerie/SK_SpikedSpiderColonyIV_Face.png) | The red leg spurs stand out more than the short dorsal spikes. The tallest swept spikes in the portrait crown the front of the abdomen. | Raise the front dorsal ridge and graduate the hooked spines toward the rear. |
