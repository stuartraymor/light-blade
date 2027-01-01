# Frost Howler groom study

The Feral Fen Howler close-up showed broad hard facets across the cheek and a segmented collar silhouette. This optional close-up export uses only Wild/SK_FenHowler.glb and procedurally generated tuft textures. Run python groom.py in this directory with NumPy and Pillow to rebuild. The original GLB stays intact.

The pass narrows 1,940 clumps along their swept axes, preserving root locations and guide direction. Three curved cards around each guide extend the tips. Another 3,460 cards use area-weighted triangles and barycentric joint weights for short growth along the underlying skin. Two uneven healed cuts follow the forehead. The original eye discs, whiskers, skin, bind matrices and nine clips are retained.

M_FrostHowler_GuardCards requires a masked, two-sided material with 0.36 threshold, roughness 0.88, vertex color multiplied by base color and the embedded GuardAtlas alpha for coverage. The 2048 RGBA atlas contains 32 authored procedural tufts. Coverage at threshold is about 33 percent. Prioritize the high-resolution solo close-up. The 757,034 triangles and overlapping masked layers carry significant skinning and overdraw cost. Test mip loss, glancing angles and silhouette shimmer before gameplay integration.

Run python verify.py for exported indices, skin weights, normals, animation identity, eye attribute identity and atlas checks. These checks passed. See the project handoff for actual in-engine validation.
