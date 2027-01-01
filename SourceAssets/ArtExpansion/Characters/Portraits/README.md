# Portrait stage

Run `python -B portrait.py` with Python 3.13, NumPy and Pillow. It reads all eleven GLBs in the sibling Artisans folder, preserving each rig, bind pose, skinned costume and idle. To rebuild a subset, use input stems such as `python -B portrait.py KaelenTrail ElderMaster`. Each output appends Portrait before the extension. Tailoring should consume these files as inputs. Keep the intermediate meshes out of shipping builds when deploying the final tailored versions.

## Changes and evidence

The prior Unreal Showcase frames showed a repeated smooth cap silhouette, uniform skin with little age contrast, flat eyebrows and eyes whose pupils were partially hidden. This pass applies independent face profiles to the existing anatomy. Jaw, bridge, cheeks, smile, lower lid, forehead, brow and temples vary by profile. The UV-space complexion pass derives blush, crease contrast, sun spotting, scars, stubble and pore relief over the retained project head texture. Hair uses swept layers, a fitted scalp and tapered locks. Facial hair grows from sampled chin and jaw vertices. The elder wears the original spectacles and the guard keeps his helmet.

Each character has a 4096-square albedo and 4096-square tangent-space normal map embedded as JPEG. The facial island receives newly synthesized detail. Background regions retain the earlier color source at resampled resolution, with flat normals outside the head region. The iris texture is 512-square and uses the source eyeball UV orientation. A CPU inspection caught and corrected a vertical gaze offset and thin coverage beneath the hair, followed by a rebuild of all eleven files. See the branch handoff for engine captures. This source inspection is not an Unreal render or a gameplay performance test.

## Integration

Preserve imported vertex colors, including on the brows slot. The brows material now holds hair, sideburns, lashes of brow hair and beards with per-strand color. If hair appears white in a target material, multiply its base color by vertex RGB. Use the existing skin and eyes slots with their embedded textures. Color inputs are sRGB, normals linear. Respect the glTF normal convention during conversion. Test helmet, coif, spectacles, beard and high-collar contact in the final animations. The painted age detail and modeled hair remain procedural. There are no facial animation controls or dynamic eye targets.

KaelenTrailPortrait has 192,704 triangles and the ten villager portraits range from 82,534 to 113,656 triangles each. These are alternate close views for hero shots. Retain simpler meshes for crowds or low hardware. The source processor keeps original binary data and appends modified arrays, allowing the same accessors to reference updated face data without changing unrelated geometry. Raw GLB file size includes superseded buffers. Cook only final selected assets.

After writing each GLB the script reopens it, compares the 53 joint nodes, skin and animation descriptors and inverse bind matrices to its input, checks all costume vertex arrays for equality, and verifies finite attribute data, unit normals, normalized skin weights and legal mesh indices. The authored profile, shading formulas and individual lock geometry are original work for Light Blade. Input provenance is documented in the sibling CHARACTERS.md and CLOSE_VIEWS.md. No additional outside material or image pixels were imported.

## Optional expressions for the tailored characters

After the tailoring stage, run `python -B expressions.py` in this folder for an in-memory validation of all eleven Tailored characters. To create export copies, choose an unused directory and pass `--out path/to/export`. Append a source stem such as `KaelenTrailTailored` to process a single character. The writer creates files exclusively, refuses existing destinations and keeps the Tailored filenames. Use a separate import destination to avoid collisions with earlier character packages.

The eight glTF position targets are Blink_L, Blink_R, Squint, BrowDraw, BrowRaise, Smile, LipPress and JawOpen. Each starts at weight zero. The left blink affects the character's anatomical left. Eye closure moves both lid margins toward a curved crease while shifting the skin forward. Brow and lip expressions move nearby cheek tissue, eyebrows and facial hair. JawOpen uses a small speech-scale hinge. Avoid combining full-strength squint with a full blink or lip compression with jaw opening until deformation checks are complete. Mouth interiors and teeth are unchanged.

The script writes a matching target list on every section, sharing zero-delta arrays where geometry is unaffected. The original neutral positions, indices, skinning and animation channels stay in place. The additional source geometry costs roughly 2.5–4.9 MB per character. All eleven inputs passed dry validation for finite displacement, bounded travel, active skin response on each shape and unilateral blink isolation. Import support, target names, exact eyelid contact, normals and clearance at the lips and eyewear must still be checked in the engine. These controls have no timed performance or dialogue keys attached.

## Optional Cast geometry refinement

Run `python -B refine.py` to test all Cast inputs in memory. Pass `--src` for a separate garment-finished folder and `--out` for a fresh destination. The stage preserves each input stem, refuses to overwrite an existing output, and never writes the Cast inputs. The function `refine(g, buf, role)` accepts a glTF dictionary, a mutable binary buffer and an input stem such as KaelenTrailTailored for use in a combined exporter.

The original Cast close-ups revealed skin protruding at the hood, high front hairlines, disconnected eyebrows, abrupt cheek contours and an exaggerated frown on the elder. This stage refits the scalp locks, adjusts the iris scale and upper lid, softens the cheek and chin transitions and reduces the extreme mouth shapes. The original Cast frames also showed white strands because the Unreal material did not reproduce their authored vertex pigment. Preserve vertex color in that material to see the intended color.

All eleven inputs passed an in-memory comparison of the original and adjusted morph deltas, joint nodes, indices, skinning, inverse binds and animation samples. The geometric adjustments act on the neutral pose, so final expression contact and appearance still need separate Unreal inspection.
