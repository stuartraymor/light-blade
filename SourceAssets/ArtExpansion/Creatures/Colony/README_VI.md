# Colony VI

The 14 ColonyVI files are the recommended foreground studies for this review. Compare the new meshes against the individual portraits and earlier ColonyV captures. These are separate rigs and in-place motions. They do not include gameplay collision tuning, crowd LODs, physics grooms or facial controls.

Use Python 3.13 with NumPy and Pillow. Run `python sixth.py` to generate this set, or pass names such as `python sixth.py CrownSpider MireWidow`. Run `python sixth.py --check` after building to evaluate structure and skinning at every exported animation key. Preserve the earlier Python sources. The generator adapts fifth.py in memory and applies the earlier contact solver to each final mesh.

## What changed

* Eight spiders have ridged jaw plates, extra inner teeth, raised eye rims and radial iris marks. Hair follows cheek curvature. Knee ribs are bound to the lower limbs. The Orb Spider has a higher stance and larger abdomen. The Stalking Spider and Moss Spiderling have longer proportions and denser facial hair. The Crown, Moonlit and Spiked variants have additional dorsal spurs. The Mire Widow has more olive-brown pigment and the Lantern Spider has longer hook tips.
* The Giant Centipede and Pearlback Larva have layered cheek shields above the pincers. The Fungal Prowler and Spore Crawler have curled petals around their mouths with different lengths and apertures.
* Root Spriggan and Timber Golem have overlapping bark strips below the eyes. The Spriggan has longer root ends. Both need review for contact with the torso during head rotation.
* All 14 exports have color variation across the surface, warmer worn ridges and new roughness values. The Unreal detail material also controls reflectivity. Preserve the UVs and vertex colors.

The eyes are fixed geometry. Fine hairs can shimmer in motion and the hook tips can overlap mouth parts in extreme poses. Ground checks are for flat terrain at exported keys only.
