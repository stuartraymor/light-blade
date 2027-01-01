# Character outfit kit

The primary silhouette comes from Rolling Meadow and Distant Ruins, Hooded Traveller at Dusk, Wildflower Valley Overlook and Kaelen Meadow HUD. The green mantle, asymmetrical hem, rolled blanket, weathered pack, carrying straps and brass hardware frame the back view. For the townsfolk, the named Hearthhaven Villagers, Mountain Village People and Riverside Townspeople images informed the workwear, layering and profession-specific accessories. No reference pixels enter the textures.

## Editable sources and validation

From this folder, use Python 3.13 with NumPy. Run each script in its own process. Build the files in this order.

1. Run `python wardrobe.py` for Kaelen, the sword, staff and ten villagers.
2. Run `python distance.py` for the lightweight character.
3. Run `python cloak_panel.py` for the cloth simulation panel and transfer table.
4. Run `python verify_wardrobe.py` to compare all 14 GLBs with their source rigs and validate geometry, weights and loop continuity.

The GLBs are directly editable in a glTF-capable DCC. The Python patterns expose material dyes, geometry, role morphs and rig assignments. Keep the original project inputs in place. The code reads them without modifying them.

## Integration

| Source | Triangles | Material slots | Use |
|---|---:|---:|---|
| Kaelen | 108,292 | 15 | Close view |
| Distance/KaelenFar | 36,116 | 6 | Lower-spec or distant substitute |
| WardSword | 7,096 | 4 | Static sword |
| Waystaff | 18,568 | 6 | Static walking staff |
| Ten villagers | 41,252–46,925 each | 10–15 | Close to intermediate views |

Import in a dedicated folder with fresh skeleton assets for review. Both Kaelen versions have the original hero.glb hierarchy and inverse bind matrices, including joint 27 hand_r. They contain no animation clips. Use existing hero animations after comparing the imported reference poses. Preserve vertex colors, especially on KaelenFar where six sections carry all the dyes. Keep albedo in sRGB and sample normal and ARM as linear data. ARM contains occlusion, roughness and metal in RGB. The embedded normals use OpenGL convention. Check green-channel handling if rebuilding materials manually. Reuse shared maps across duplicate imports.

The sword and staff have their grip center at local origin and longitudinal direction along glTF +Y. Use the hand_r grip frame described in SourceAssets/models/grip.json, with a per-prop rotation to align its long axis with the intended grip axis. Test swing and staff-ground contact before deployment. The scabbard stays on the belt. Do not add another copy of existing procedural traveller accessories.

Kaelen's cape blends spine_03 and pelvis. For cloth work, CloakSim.obj supplies a 406-vertex, 728-triangle surface sampled from the near cape in glTF coordinates, meters, Y up. CloakSim.csv maps one-based OBJ indices to zero-based vertex indices in the original pine primitive and suggests a max-distance field in centimeters and a normalized wind weight. Transfer by position after import if UE reorders vertices. Pin the upper panel beneath the backpack. Fit pelvis, thigh and back colliders and transfer simulation from this panel to the mantle and fringe only. This panel has no runtime binding or Chaos solver setup. Disable secondary simulation at distance.

Smith, Farmer, Guard, Wayfarer and Stablehand use folk_m. Merchant, Hunter, Innkeeper, Healer and Elder use folk_f. Each preserves the source bind pose and includes a six-second loop named after the occupation with an Idle suffix. The clips adjust the original idle with role-specific reach, wrist rotation, gaze, torso movement and stance shifts. These are ambient gestures. Tool contact, prop IK and complete work cycles remain to be authored.

## Review status

A local geometry inspection of Kaelen exposed a scabbard piercing the cloak and excessively rounded shoulders. The revised sheath clears the cape in bind pose and the shoulders use overlapping curved lames. CPU checks also informed the apron and hair changes on the smith. The source verifier checks joint transforms and hierarchy, exact inverse binds, normalized weights and normals, finite attributes, legal indices and matching loop endpoints. See the branch handoff for separate Unreal validation.

The character set remains a first art pass. The shared base faces, hair strips, limited aging and fabric response need further close-up work. Check for garment intersections through roll, sit, sprint and attack poses. The low version is a separate mesh. No automatic LOD transitions or frame rate measurements are supplied by these scripts.

## Source and license ledger

- SourceAssets/models/hero.glb, folk_m.glb and folk_f.glb supply the original project bodies, rigging and clothing. The hero idle supplies the baseline pose sequence. The project generator tools/build_humans.py credits CC0 MakeHuman data and the CC0 Universal Animation Library. The ten variants preserve that provenance.
- SourceAssets/tex/eye.jpg, skin_diff.jpg and skin_nor_gl.jpg are the project maps generated in tools/build_nature.py, including the existing MPFB facial masks. No new external face imagery was used.
- The project tiles rough_linen and fabric_leather_02 supply diffuse, ARM and OpenGL normal maps for clothing and equipment. The identifiers correspond to Poly Haven's [Rough Linen](https://polyhaven.com/a/rough_linen) and [Fabric Leather 02](https://polyhaven.com/a/fabric_leather_02). Poly Haven's [CC0 asset license](https://polyhaven.com/license) requires no attribution. The embedded files were read directly from SourceAssets/tex.
- New garment patterns, accessory geometry, facial hair additions, sword, staff, panel, dyes, procedural adjustments and scripts were created for Light Blade. No new third-party models or animation downloads were used.
