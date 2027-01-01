# Workshop tools

TradeTools.glb contains 11 static meshes. Import without combining. Mesh origins intentionally overlap. Local +Y is up in the GLB and the authoring unit is one metre. Use one node per attachment. Start from the existing hand_r or hand_l transform and rotate to the desired contact and wrist angle. The handle or contact is centered on the local origin. These props are independent of any hero or villager rig and are not automatically equipped.

| Mesh | Suggested use | Dimension along Y | Origin |
| --- | --- | ---: | --- |
| TT_ForgeHammer | Smith | 365 mm | Bound hickory handle |
| TT_Mortar | Healer | 104 mm | Bowl foot, palm support |
| TT_Pestle | Healer | 233 mm | Narrow shaft |
| TT_GlazedStein | Innkeeper | 177 mm | Side handle |
| TT_CopperPurse | Merchant | 267 mm | Drawstring loop |
| TT_CurryBrush | Stablehand | 140 mm | Palm strap |
| TT_HarvestHook | Farmer | 391 mm | Leather wrap |
| TT_Quiver | Hunter | 712 mm | Side loop |
| TT_ThornCane | Elder | 1,201 mm | Wrap, approximately 1,038 mm above tip |
| TT_WatchLantern | Guard | 356 mm | Bail |
| TT_Waybook | Wayfarer | 227 mm | Spine |

The lantern includes an unlit candle. The quiver is for a carrying pose or separate placement. Check existing costume equipment before attaching duplicates. For a planted cane or hammer strike, align the action with the ground or work surface in the receiving scene. Socket offsets, finger posing, collisions and lighting effects have not been authored.

## Build and QA

Run python -B craft.py using NumPy, Pillow and the Forest/grove.py helper in this worktree. Then run python -B inspect_tools.py. Optional --image produces a local orthographic pivot sheet for modeling QA. The independent reader validates GLB headers, texture consistency, finite attributes, normals, triangle area, index limits, scale and presence of geometry near the grip. A first silhouette inspection led to a broader harvest blade, lantern hinge posts and three more precise handle origins.

Original procedural model geometry for Light Blade. Embedded 512 px PBR derivatives use the existing SourceAssets/tex files from [Poly Haven](https://polyhaven.com/license) under CC0, with no required attribution. [Rough Wood](https://polyhaven.com/a/rough_wood) and [Fabric Leather 02](https://polyhaven.com/a/fabric_leather_02) provide albedo, normals and packed AO, roughness and metallic. [Rust Coarse 01](https://polyhaven.com/a/rust_coarse_01) provides surface normals on metal.
