# Close character handoff

Use **KaelenTrailClose** and the ten **MasterClose** villagers for foreground review. Keep one character variant visible at a time. The source GLBs are in [Characters/Close](../Characters/Close). Unreal package paths follow `/Game/LightBlade/ArtExpansion/Characters/Close/<name>/<name>/SkeletalMeshes/<name>`. The earlier Cast, Artisans and base meshes remain alternatives. Check dependencies before excluding them from a cook.

| Source tier | Triangles per character | Sections |
|---|---:|---:|
| KaelenTrailClose | 222,642 | 16 |
| Ten MasterClose villagers | 96,336–137,832 | 12–17 |
| KaelenFar | 36,116 | 6 |

KaelenFar is a separate outfit and mesh. Automatic LOD switching and an integrated GPU frame budget remain unverified.

## Rebuild and review

In a clean copy, follow the [base kit](../Characters/CHARACTERS.md) and [close-view builds](../Characters/CLOSE_VIEWS.md) first. Then run these scripts from Characters with Python, NumPy and Pillow. Keep the order below.

1. `Portraits/portrait.py` builds 4K face maps, individual eyes and hair from Artisans. `Tailored/tailor.py` adds fitted clothing and eases villager shoulders in the idles.
2. `Portraits/expressions.py --out Cast` writes eight neutral facial controls. Use an empty destination. `close.py` then applies garment fitting and facial corrections and checks the exported Close files against Cast. Existing Close files are checked and skipped. Move to a fresh output tree for a rebuild.
3. In the isolated Unreal project, [import_art.py](import_art.py) imports missing assets. [attire.py](attire.py) expects both Cast and Close imports and rebuilds their material assignments. Follow with [bind_close.py](bind_close.py) to persist local material parents and [skin_balance.py](skin_balance.py) to apply the final skin shader. Include Materials/Close and Textures/Attire with the meshes. The brows slot needs vertex RGB through M_Locks to avoid white hair. The attire masters use linear 1K masks and DirectX normals. See [surface notes](../Textures/Attire/README.md).

All eleven source exports passed preservation checks for 53-joint skinning, inverse binds, indices, idle samples and eight morph deltas. Preview left and right blinks, squint, brow draw and raise, smile, lip press and jaw opening in Unreal. The shapes have no dialogue or timed facial performance. Check eyelid contact, beard clearance, mouth interiors and hood and hat intersections through motion.

## Integration limits

Preserve the original skeletons. Test compatibility on duplicates before connecting shared animations. The [work importer](work.py) targets the **Cast** skeletons. Retarget or explicitly verify compatibility with Close before using the job clips. Tune hand contacts and foot locks against each workstation. Kaelen retains hand_r and a visible sheathed sword. Separate or hide the carried hilt during draws. Refit the RangerSim panel to the final cloak and bind Chaos Cloth before testing stairs, rolls and attacks.

## Provenance

The [source register](../Licenses/SOURCES.md) and [character ledger](../Characters/CHARACTERS.md) cover inherited assets. The project generator identifies MakeHuman and Universal Animation Library inputs as CC0. Keep the original project records for those inputs and the MPFB skin masks. The project copies of Rough Linen and Fabric Leather 02 correspond to Poly Haven's [CC0 library](https://polyhaven.com/license). Portrait refinements, garment patterns, role motions and Attire detail maps were authored for this project. Reference images guided appearance only. Historical source provenance has not been independently verified for every file. Check the original dependency records before distribution.
