# Sunfield grass blade surface

Use the 1K pair for the integrated graphics profile. The 4K pair supplies close-up source textures. Select one pair per profile. The generator creates original procedural maps for Light Blade with no external texture input. Run python build_blade.py with NumPy and Pillow to rebuild and verify the four PNG files.

## UVs and materials

The Sunfield grass strips in highland.py use UV0 across each blade from U 0 to 1, with V 0 at the base and V 1 at the tip. Sample once and clamp on both axes. The maps follow this layout for SF_Oat, SF_Fescue, SF_Bent and SF_Sedge, both Near and Far. Apply via a grass material override on those meshes. Other botanical meshes share the original material slot and may have incompatible UVs.

| Map | Unreal settings | Connection |
| --- | --- | --- |
| T_SF_Blade_Masks, red | Masks, sRGB off | Multiply vertex RGB by this near-white scalar for base color. |
| Same map, green | Linear | Connect to roughness. |
| Same map, blue | Linear | Multiply tinted base color by this transmission mask for a Two Sided Foliage subsurface color. |
| T_SF_Blade_N | Normalmap, sRGB off, DirectX, no green flip | Connect to tangent-space normal. Reduce strength if tips shimmer. |

Keep the material opaque and two-sided. The geometry forms the silhouettes. Reserve vertex alpha for wind. The midrib and vascular bundles transmit less light than the margins. A shallow crease, irregular cuticle and worn patches break up smooth highlights. Normals assume a blade roughly forty times longer than wide. For distant foliage, skip the normal sample and retain base tint.

The generator validates each decoded PNG against its source array. Surface channels were inspected individually. Final backlighting, mip response, wind and frame time need evaluation on the target hardware.
