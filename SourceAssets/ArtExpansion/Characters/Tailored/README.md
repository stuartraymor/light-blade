# Tailored characters

The 11 files here are alternatives to the Artisans meshes. Inputs are the corresponding Portraits GLBs. No map, gameplay or shared skeleton edits are required. Use one version per character. Keep the existing hand_r convention. The faces, eyes, hair, skeleton and inverse bind matrices are unchanged from Portraits. The added clothing primitive is last. Material names and primitive indices for the face are stable for a follow-on morph pass.

Run Python with NumPy and Pillow. Use python -B tailor.py after all Portraits inputs have been generated. Use python -B audit.py for a sequential mapped-file inspection. The garment generator uses wardrobe.py and ranger.py in the parent folder. Its --test mode exercises the original Artisans sources without writing GLBs. Each output preserves the original clips with an adjustment to the ten villagers' idle upper arms only, opening them slightly to clear the belts. Kaelen's idle is untouched. Attach any supplementary action clips against the corresponding skeleton after import.

## Design changes

The Trades and Showcase captures showed similar skirt and apron outlines, repeated belts, plain smooth sleeves and hands entering belt pouches. Hearthhaven Villagers, Mountain Village People, Riverside Townspeople, Hooded Traveller at Dusk and Wildflower Valley Overlook informed muted dye, banding, split cloth fronts, overlapping leather and worn hems.

* The smith has a soot-dark protective bib, the farmer a short ochre split wrap, and the stablehand a sloping work apron with a washed brown finish.
* The merchant wears a long blue-green split front and asymmetric yoke. The healer has a pale work bib and the innkeeper a rust-dyed side-cut panel. The elder has deeper shoulder folds, hanging fringe and a muted plum border.
* The guard has a blue tabard under the armor. The hunter has cropped side panels and fringe. The wayfarer has a dropped single side and studded edges.
* Kaelen has bias binding on the cloak, stitch rows weighted to the drape, a green shoulder layer, short split coat fronts and pack fittings.

Original procedural color cloth maps are embedded as 1K JPEGs. They combine weave, mottling, edge tapes, grime and broken stitching. Normal and packed response maps reuse the input shirt material. Remaining inherited materials and meshes retain their upstream licenses. See the parent character provenance and Portraits notes.

## Fit and limits

fit.csv records measurements in millimetres. Height excludes hats and hair. Shoulder and arm measures are joint distances. Wrist radius measures the smallest horizontal distance to the pelvis in sampled idle frames. The last six columns are sampled nearest-vertex distances from outer clothing to interior clothing in the bind pose, first at the top 72 mm, then above 900 mm. These distances are conservative estimates, not collision tests.

The initial posed silhouettes were checked offline. The generator checks array dimensions, finite values, vertex weights, indices and preservation of animation samples except the adjusted shoulders. The audit checks unchanged face attributes and bind matrices. Check sleeve, tippet, skirt and pouch contacts in engine under all action clips. Layer overlaps and occasional poke-through remain possible. This tier targets close views and does not supply a new distance tier or a simulated cloth asset.
