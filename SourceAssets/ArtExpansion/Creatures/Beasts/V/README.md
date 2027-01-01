# Beast V

The twelve BeastV files in the [Beasts folder](..) use the previous [Unreal review](../IV/README.md) as the source of individual sculpt targets. All remain skinned studies, with embedded maps and in-place motion. The quadrupeds use 1024 px textures with extra pigment variation and finer hair ribbons on mammals. Keep vertex colors, UV0, double-sided hair, normals and the original joint hierarchy when importing.

| Subject | Changes | Review in motion |
|---|---|---|
| Ashen Ridgeback | Leaner rib cage with a narrow long-haired crest and cropped flanks | Rib contact under shoulder rotation |
| Bramble Hound | Raised wrists, splayed knuckles and hooked claws | Reach at forefoot plant |
| Briar Boar | Overlapping nasal shields tapering from the frontal bone | Shield clearance beside the eyes |
| Coal Whelp | Short ears, forward horn roots and swept ridged shafts | Horn and mantle contact |
| Horned Toad | Reduced crown coverage and extended oral crease with a rolled lower edge | Lip continuity under the cheek |
| Ironhide Monitor | Small granular scales beneath pointed back and tail scutes | Gaps between scales on the inner tail bend |
| Moorland Bull | Wider, shorter muzzle with larger nostrils and folded bridge | Upper and lower dental clearance |
| Ossuary Hound | Slimmed scapula with a raised ridge and sharp distal point | Blade and ribs at full stride |
| Skull Crawler | Extended articulated finger shapes and individually curved claws | Toes are still bound to the foot joint |
| Skull Hound | Reduced tail core with repeated bony processes | Tail segments during a sharp turn |
| Thornback Cat | Shorter muzzle, divided whisker pads and a pinched nose | Lip and canine intersections |
| Wolf Demon | Tapered shoulder and torso coat, finer mantle strands and chest markings | Check shoulder coverage and overdraw at close range |

## Rebuild

Use Python 3 with NumPy and Pillow. In Beasts run `python V/build.py BriarBoar` for example, substituting the name between SK_ and BeastV for the other quadrupeds. Run `python V/wolf.py` for the Wolf Demon. The scripts share the surface, limb and animation utilities in IV and the wolf generator uses the original BeastII file. Run `python verify.py` from Beasts to check all generations.

The validation script checks the GLB container, indices, finite values, normalized normals and weights, joint references and animation channels. It cannot test ground contact, visual likeness or performance. The original rigs and separate hard surfaces can still intersect in extreme poses. Reserve the full-resolution models for review pending lower-detail variants and profiling.
