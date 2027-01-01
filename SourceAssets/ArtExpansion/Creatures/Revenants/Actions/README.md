# Single-action clips

These original clips contain one action each, the matching joint hierarchy and inverse bind matrices. They intentionally omit mesh and texture data. Pair each file with the mesh of the same name before the action suffix in the parent folder. The single root stays at the origin, with in-place travel on hips. Preserve those translations. Character movement, events, damage windows and collision remain gameplay tasks. Imported clips should use their exact associated skeleton. Some import pipelines need explicit skeleton selection for animation-only glTF files.

| Mesh | Action | Duration | Suggested sample | Motion |
|---|---|---:|---:|---|
| SK_HartWarden | Gore | 1.94 s | 0.84 s | Drops its antlers, drives forward and snaps upward |
| SK_GrieverHollow | Stumble | 2.25 s | 0.92 s | Recoils sideways and steps to catch itself |
| SK_ShroudVeil | Reach | 2.60 s | 1.19 s | Raises one arm, extends both hands and closes its fingers |
| SK_VesperTalon | Swoop | 2.24 s | 1.17 s | Crouches, beats its wings, tucks the legs and dives with extended claws |
| SK_BlackthornLord | Cleave | 2.08 s | 1.01 s | Raises its integrated sword, turns through the strike and recovers |

Run python motions.py here with NumPy to rebuild from the adjacent source GLBs. The authored timing curves are sampled near 60 Hz. Analytic leg IK holds planted ankles and the sword hand compensates for the arm chain to preserve the blade arc. Run python check.py for structural and contact checks. Optional --preview uses Pillow to produce a local diagnostic point projection of the skinned geometry.

All five clips passed pose reconstruction, hierarchy and inverse-bind comparison, finite-key, unit quaternion, timing and return-to-bind checks. Tested ankle drift rounded to 0.0 mm during planted intervals. The Griever stepping foot and Vesper's airborne interval were excluded. CPU-skinned silhouettes were inspected during windup, strike from two angles and recovery. These checks do not validate collision, root-motion integration or the imported animation. Allow extra space for the knight's blade and Vesper's wings. Review motion in engine before gameplay use.
