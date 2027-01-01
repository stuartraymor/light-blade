# Close-view character revisions

Build these after the base character kit. Each invocation starts in this directory with Python and NumPy.

1. Run `python ranger.py` to write KaelenRanger.glb.
2. Run `python ranger_panel.py` to write RangerSim.obj and RangerSim.csv for this cloak.
3. Run `python artisans.py` to build ten roles under Artisans.
4. Run `python trail.py` for Artisans/KaelenTrail.glb.
5. Run `python verify_wardrobe.py` to check all 26 body, prop and distance GLBs. The separate Extras action generator verifies its own ten skeleton tracks.

## Ranger

The Kaelen and Crossing engine images revealed regular pleats, a dark blocky pack and a lack of trim. Wildflower Valley Overlook shows a windswept hem, a sagging flap, tightly bound pockets and a weapon rising over the shoulder. This close variant has a recut asymmetric cloak with tears and hanging threads, a folded hood, a canted bedroll, curved leather flap, gusset pocket, layered harness, small compass rose and a diagonal sheathed sword. The sheathed sword is built into the rig. Avoid a visible duplicate during weapon draws. The original hip-scabbard version remains available.

The new mesh has 138,042 triangles in 15 material slots. The same 53-joint hero bind and hand_r are retained. Transfer RangerSim only onto the revised mantle and fringe. This simulation proxy has 560 vertices and 1,020 triangles. See the original character guide for units, pin weights, vertex mapping and solver setup. The solver remains unbound. Check the diagonal sword and straps against the hood, cloak, shoulder and upper arm during attacks before using this version in combat.

## Artisan set

Market, Forge and Travellers showed bright angular hair strips, similar waistlines and aprons crossing belt hardware. The Master variants use modeled locks, new face proportions, local age shading, selective braids and beards, recut collars, deeper layered garments, stitched waist treatments and occupation equipment. Examples include the smith's hammer, the stablehand's horseshoe, the healer's coif, the elder's spectacles, the guard's helmet and the hunter's arrows. Work tools are carried on the outfit. The extra occupational motions still need prop handoff and contact work.

Each role retains its source body hierarchy, bind matrices and six-second idle. Close meshes range from 54,688 to 65,958 triangles in 11 to 16 sections. The original villagers are available for comparison at lower geometry cost. Check hair, apron fit, arm reach and prop collisions in motion. Facial differences are sculpted deformations of two human bases and are not independent scans or facial animation rigs.

All new geometry, procedural adjustments and scripts use the source and license ledger in CHARACTERS.md. No additional outside material was introduced.


## Trail idle

Artisans/KaelenTrail.glb combines the same equipped KaelenRanger mesh with a 2.5-second KaelenTrailIdle clip. Use this variant to capture a natural pose instead of the bind pose. The 53-joint hierarchy and inverse binds are checked against SourceAssets/models/hero.glb. The clip is derived from its CC0 Universal Animation Library idle. The source endpoints differed slightly, so the final six sample intervals are eased to meet the start pose and the adjusted quaternion samples are normalized. The generator verifies all 89 animation accessors after writing. The final loop endpoint delta is zero. Static rotation channels retain one sample each.
