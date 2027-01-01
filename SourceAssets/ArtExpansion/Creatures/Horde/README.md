# Elder horde revisions

The Revenants and NightWatch Unreal captures showed the same torso and head treatment on several enemies, visual gaps in the gargoyle wing membranes, and a knight helmet with the visor obscured. This set preserves the initial studies elsewhere. Compare each Elder to its predecessor under the same lighting.

| Mesh | Tris | Joints | Changes |
|---|---:|---:|---|
| SK_HartElder | 87,164 | 29 | Taller body, hooked ears, dried antler streamers, root collar and intercostal sinews |
| SK_GrieverElder | 74,756 | 29 | Shorter, partially fleshed torso, damaged eye, broken manacles, exposed tendons |
| SK_ShroudElder | 61,948 | 29 | Narrow robe, torn points at the hem, recessed face and luminous eyes |
| SK_BlackthornElder | 65,972 | 29 | Fluted visor, raised bronze trim, split crimson surcoat and integrated sword |
| SK_VesperElder | 84,348 | 31 | Wider stance, horns, bowed membrane panels, secondary wing veins and animated wings |

Run python build.py Hart here with Python 3, NumPy and Pillow. Substitute Griever, Shroud, Blackthorn or Vesper. Run python verify.py for structural checks. These files are original authored extensions of the procedural study set, with no external mesh or texture inputs. See the parent README for references, material usage, dependencies and source terms.

All five passed structural checks and a source silhouette review. Import each into a distinct directory and use its own skeleton. Bind proportions differ. All have eight draft clips using the shared A_Diremaw_ prefix. These are locomotion and action tests. Jaw animation has little or no visible effect under a closed hood or helm. Blackthorn needs sword-specific choreography for actual combat and its blade is part of the hand mesh. Shroud needs cloth simulation or a dedicated lower hem rig. Vesper has looping wing flex but no complete flight cycle. Overlap remains possible in the armor, torn robe and shoulder transitions. Body widths, teeth and claw shapes still reflect the common skeleton family. Verify silhouette, animation contact and material fidelity in engine before production integration.
