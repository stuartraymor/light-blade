# Creature microdetail

Each pair is a 1024 by 1024 seamless tile with a DirectX tangent-space normal and a packed linear mask. Procedural height, wear and pore patterns use periodic coordinates. No reference-image pixels are embedded.

| Pair | Pattern | Mean roughness |
|---|---|---:|
| Hide | Stretched grain, raised scar edges, scattered pinpricks | 0.635 |
| Bone | Longitudinal channels, pits and uneven weathering | 0.654 |
| Carapace | Glossy interlocking plates, pits and scuffs | 0.356 |
| Bark | Vertical fibers, broken ridges and damp fissures | 0.625 |

## Material inputs

Set both maps to wrap in U and V and disable sRGB. Sample _N using normal compression with green flip off. Blend with the primary tangent normal. Sample _CRD as masks. Red is cavity, with white for open surfaces. Green is linear roughness. Blue is brightness centered at 0.65. Use B / 0.65 as a neutral-mean multiplier and adjust its strength by interpolating from 1. Bone and bark run along V.

## Rebuild

Run python generate.py in this folder with NumPy and Pillow to rebuild all eight PNGs from deterministic seeds. The generator processes one category at a time. Run python verify.py to check dimensions, RGB encoding, wrap-edge differences, decoded normal lengths and mean brightness. Surface scale, mip behavior and compression still need checking on the intended material.
