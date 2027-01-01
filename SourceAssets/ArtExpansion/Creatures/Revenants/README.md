# Revenant facial and anatomical revision

The Showcase Elder close-ups exposed round eyes over a shared protruding snout, a dark hood without a face, simplified elbows and exposed gauntlet hands. The studies in this folder use the project references Antlered Forest Horror, Graveyard Revenant, Veiled Ruin Wraith, Corrupted Knight and the Dark Forest Creature Group. The skulls use continuous contoured surfaces with orbital depressions, a nasal opening, malar arches and jaw-driven dentition. The body pass replaces the even rib pattern, adds muscular insertions around knees and elbows, models dorsal hand tendons and varies the damaged tissue. A source geometry inspection prompted an additional throat fill and changes to the cheeks, socket depth and eye placement.

| Asset | Triangles | Joints | Distinguishing details |
|---|---:|---:|---|
| SK_HartWarden | 135,892 | 29 | Extended nasal bones, heavy antler roots, lower fangs, tufts and hanging moss |
| SK_GrieverHollow | 116,516 | 29 | Collapsed orbital tissue, missing teeth, broken ribs, hanging hair and exposed cheek tendons |
| SK_VesperTalon | 112,788 | 31 | Broad basalt face, low brow, radial ears, upswept horns, active membrane wings |
| SK_ShroudVeil | 97,796 | 29 | Recessed pale face, layered cowl, chain and pendant, ragged sleeves and skirt |
| SK_BlackthornLord | 82,614 | 29 | Vented closed visor, plume, stepped spaulders, tassets, knee cops and armored digits |

Run python build.py Hart here with Python 3, NumPy and Pillow, substituting Griever, Vesper, Shroud or Blackthorn as appropriate. The anatomy.py module contains this pass. The underlying code is forked from the project's original Horde generators. Geometry, vertex paint and embedded 1024 textures are programmatically authored without reference pixels or external assets. No additional attribution is required for imported assets.

Run python verify.py to check normals, indices, weights and motion. All five exports passed. All eight animation channels and key data sets per asset were compared to the matching sibling Horde file and match byte for byte. Import separately to retain material slots, vertex color and the 29 or 31 joint skeleton. Refer to the parent notes for material setup. The inherited clips remain motion tests. The closed helm obscures jaw motion. The integrated blade, horn tips, torn cloth, long hair and layered accessories require clipping checks at extreme poses. Skin-driven cloth is not simulated. Review retargeting, close-up surfaces and frame cost before use in gameplay.

## Unreal close-up review

The five Feral face captures document the revised designs under forest lighting. The standalone action tests in Actions are separate from the original eight clips. See Actions/README.md for sample times and verification details.

- Hart Warden has a clear deer-like muzzle and exposed jaw. The orbital lip is uniformly thick, the hair falls in straight locks and the highest tines leave the frame. Pull the camera back for Gore, then taper the orbital margins and vary lock lengths.
- Griever Hollow shows a missing tooth, one damaged socket and ruptured chest tissue. The other eye and nose reflect bright pinpoints. Increase the wet material roughness, then recess the nostrils and blend the loose tissue into the chest.
- Shroud Veil has a more readable face against the cowl. The hood rolls are thick and regular, and the mouth cavity catches a sharp highlight. Soften the wet response and vary the hood thickness. Use Reach to test sleeve folds.
- Vesper Talon has stronger cheek planes and a broad horned silhouette. The wing on the left of the frame intersects the boulder behind it. Move the actor into open space before reviewing Swoop and soften the rigid chest-to-shoulder transition.
- Blackthorn Lord has clear stepped armor and rivets. The narrow visor clips to white, and the metal has a pronounced pebbled highlight. Reduce visor emission and steel normal strength, then inspect the wrist through Cleave.
