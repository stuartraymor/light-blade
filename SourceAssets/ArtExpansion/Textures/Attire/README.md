# Attire microsurfaces

Two original tileable texture sets extend the character look development. Run `python -B weave.py` with NumPy and Pillow to regenerate all files and quality.json. The authoring script uses periodic numeric fields only. No images or external texture libraries are sampled. Both sets were created for Light Blade.

| Set | Physical repeat | Intended use | Runtime mean roughness |
|---|---:|---|---:|
| TackLeather | 18 cm square | Pack flap, straps, bracers, worn boots | 0.515 |
| StormCanvas | 24.5 cm square | Dyed waxed outer cloth, apron, bedroll | 0.735 |

TackLeather combines irregular pebbled hide, tiny pores, compressed creases, lifted surface fibers and interrupted scuffs. StormCanvas uses offset warp and weft intersections, spun filaments, thicker uneven yarns and variation in wax coverage.

## Material setup

- Begin with the two 1K files per surface. Use 2K for close studies. Use wrap addressing on both axes, generated mipmaps and the same UVs on both samples.
- N_DX is a tangent-space DirectX normal. Import with normal compression, sRGB off and no green flip in Unreal. Combine with the garment's broad fold normal using angle-corrected normal blending. Reduce the strength of any existing fine grain to avoid doubling relief.
- RTW is a packed RGB mask. Use mask compression and sRGB off. R is absolute roughness. G is a scalar dye modulation centered near 0.5. B is wear, with 1 identifying exposed or abraded areas. A starting linear-color multiplier is `0.55 + 0.9 * G`. Blend a lighter, less saturated version of the chosen dye into that result with `0.25 * B`. Keep metallic at zero. Use the original garment's separate occlusion mask where available.
- Height is a 16-bit grayscale source. Decode as `(sample - 0.5) * 0.6` millimeters. The runtime normals already include this relief. Reserve the height for offline baking or inspection.

## UV scale and placement

Set UV0 so one repeat covers the physical distance above. On a panel with one UV unit across 90 cm, multiply UV0 by 5 for leather, or by 3.6735 for canvas. If U and V have different authored densities, correct each component using the measured panel dimensions. Align canvas warp along the long seam, corresponding to the V direction. Avoid diagonal stretch near collars and cuffs. Rotate separate leather pieces to vary the crease direction. Offset UV islands per piece, retaining the same offset for the normal and mask. Never apply wear to skin, eyes, metal, facial hair or jewelry.

The raw 1K pair should remain a separate look-development option until a material instance references it. For crowd LODs, disable the added detail or allow the textures to stream down.

## Quality checks

The generator evaluates one material at a time in 64-row bands. It area-filters the height and masks to 1K, then recomputes normals with periodic derivatives at the lower density. It reopens every PNG and checks exact sample equality. Both normal maps at both sizes passed the positive-Z and unit-length checks within quantization tolerance. The per-axis mean jump across the repeat edge was at most 1.263 times the mean adjacent-texel jump inside the map. The quality file includes each ratio and channel statistics. A separate CPU grazing-light inspection centered the wrap seam in both directions and showed continuous grain and weave. Unreal material response and frame time depend on the final material and hardware.
