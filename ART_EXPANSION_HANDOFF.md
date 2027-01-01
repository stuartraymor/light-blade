# Light Blade art expansion

**Art review build for UE 5.9** · branch `feature/aaa-art-assets` · based on `143ab2b`

Open [the Unreal capture gallery](SourceAssets/ArtExpansion/Documentation/Review.html) and [the source inventory](SourceAssets/ArtExpansion/Documentation/Inventory.csv). Use the interactive comparison below for monsters and Faces for the latest character pass. Wildlands, Showcase and Trades show earlier work. Valley shows the earlier grass coverage and background. Roster contains earlier bind-pose tests. The older group views expose previous issues and are retained for comparison.

## Foreground creature pass

Open the [53-monster comparison](SourceAssets/ArtExpansion/Documentation/MonsterReview.html) and [creature integration notes](SourceAssets/ArtExpansion/Documentation/CreatureIntegration.md). The [mesh inventory](SourceAssets/ArtExpansion/Documentation/Monsters.csv) identifies current builds and earlier revisions. Use the exact UE package paths in the inventory. Some Interchange asset names are shortened. Each subject has a full-body capture, facial study, skinned source model and animation clips. The viewer links each illustration to its 3D interpretation.

Use [CurrentMonsters.csv](SourceAssets/ArtExpansion/Documentation/CurrentMonsters.csv) as the merge roster. The 53 version VI models have 347 clips. Each row lists the mesh, skeleton, physics asset, source and animation packages. Keep IV and V for comparison only. Do not spawn the older versions or treat them as LODs. The two earlier Wolf Demon source GLBs are generator inputs only. The viewer shows the individual reference, full body and face. Compare with previous switches the left pane to V.

UE 5.9 reloaded 5,188 packages in this expansion, including 242 skeletal meshes and 1,360 animation sequences. See the [reload audit](SourceAssets/ArtExpansion/Documentation/Unreal.csv) and [retention report](SourceAssets/ArtExpansion/Documentation/Retention.md). The engine checks sample four times per animation. Expression, fur, foot placement and garment motion still require manual review. The high triangle counts need profiling and LOD work before gameplay deployment.

Transfer Handoff-05 by normal file copy. The local C drive staging copy uses NTFS hard links for large binaries. Editing them in place could change the art worktree. Use a separate integration copy. Keep all relative paths intact. Merge art only. Preserve any older packages referenced by the destination project until those references are migrated.

## Previous character and environment pass

The [monster gallery](Reference%20Art/Monsters/Individual%20Portraits/Gallery.html) and [CSV index](Reference%20Art/Monsters/Individual%20Portraits/Index.csv) are a separate visual library. Preserve the Reference Art tree alongside the source folder. The generated PNGs are visual targets. The original illustrations take precedence if details differ. Creature names are working labels. The new roster covers the Rootcoil set and all other indexed individual portraits.

Review the Close character variants for updated skin, clothing and expressions. The Cast skeletons own the Work clips. The Portraits and Tailored files are source stages. TradeTools contains separate occupational props. Recheck hand placement before attaching them. See [character notes](SourceAssets/ArtExpansion/Documentation/Close.md).

Compare Creatures/Groom with Wild for fur coverage and Rot with Revenants for the exposed ribs, skull and antler shapes. Actions holds five attacks for Revenants. The detail meshes and transparent hair cards need LOD and overdraw checks on target hardware. Test the antlers, wings, claws and clothing throughout the motion range. Several jawlines, limb transitions and hair clumps remain visibly stylized compared with the illustrations. Check eye color under gameplay lighting. No frame time measurements or shipping approval are implied.

Run work.py, attacks.py, attire.py, bind_close.py, skin_balance.py and irises.py after the base import for the new packages. Run bestiary.py with Pillow to rebuild the concept gallery. No changes to gameplay or active project files are required to view either gallery.

### Review data

Before the new monster work, the UE 5.9 audit loaded 2,375 saved packages with zero unassigned mesh material slots. It sampled each of 319 animation sequences four times. The package set contains 83 skeletal meshes, 83 skeletons, 83 physics assets, 99 static meshes, 636 textures, 1,061 material instances and 11 parent materials in addition to the clips. It includes variants and earlier passes. The previous 142 GLBs include source stages and animation-only exports. That stage had 184 Unreal review images.

The second pass rebinds the imported local material instances for all 22 Cast and Close variants and six creature meshes. The new iris pigments are visible in Dread. The earlier red skin scatter was excessive in frontal lighting. The final complexion pass uses default lit shading. Check again in the final lighting setup.

- [Portrait coverage](SourceAssets/ArtExpansion/Documentation/MonsterCoverage.md) lists the new correspondence between each generated portrait and its dedicated mesh. The solo original illustrations are linked from the reference gallery.
- [Character costs](SourceAssets/ArtExpansion/Documentation/CharacterCosts.csv) compare eleven Cast and Close pairs. Each Close character retains 53 joints and eight facial targets.
- [Creature costs](SourceAssets/ArtExpansion/Documentation/CreatureCosts.csv) compare the 13 new creature meshes with earlier variants. FrostHowler reaches 757,034 source triangles. Reserve that version for close inspection pending performance tests.
- [Unreal audit](SourceAssets/ArtExpansion/Documentation/Unreal.csv) lists persisted assets. Temporary review sequences are excluded. The gallery includes earlier captures for comparison. Some older shots show incorrect hair and eye colors.

## Merge

1. From a clean integration worktree with Git LFS available, merge the art branch or copy **only** `Content/LightBlade/ArtExpansion`, `SourceAssets/ArtExpansion` and this document from Handoff-05. Use the same relative paths. Do not import the GLBs over the delivered packages. Keep the whole Content subtree together to preserve material, texture and skeleton references. The handoff has hydrated files and can be copied without a Git checkout.
2. Open the merged project in Unreal 5.9. Keep the Interchange glTF material parents available. Inspect `/Game/LightBlade/ArtExpansion` in the Content Browser. The [UE package list](SourceAssets/ArtExpansion/Documentation/Unreal.csv) gives object paths. The importer nests a second folder named for each GLB. Open SkeletalMeshes or StaticMeshes under that folder.
3. Assign selected assets in a test level on the integration branch. The game does not switch to them automatically. This branch adds no gameplay references, levels, project settings, shared skeleton edits, saves or lighting changes. The review scripts spawn temporary actors under the engine Entry map in dedicated commandlets. Keep them out of a live editor session.
4. Limit cooked assets to the chosen variants. The kit includes previous passes for comparison and separate lower-detail meshes. It is not a suggested shipping manifest.

## First choices from the first pass

| Asset | Recommended review version | Notes |
| --- | --- | --- |
| Horned wolf | Creatures/SK_DiremawDefiant | Snarl clip Defiance, then Survey, Walk, Run, Bite, Lunge, Rake, Stagger and Fall. Try Defiant_Low for runtime. Rime has a less dense coat. |
| Antlered horror, revenant, stalker, gargoyle, knight | Creatures/Horde | HartElder, GrieverElder, ShroudElder, VesperElder, BlackthornElder. The shared Diremaw clip prefix does not imply identical proportions. |
| Spider, skeletal hound, small demon | Creatures/Pack | BroodRegent, CarrionFang, WhelpCinder. Base versions under Creatures support additional encounter variations. |
| Kaelen | Characters/Artisans/KaelenTrail | Complete travel outfit with idle. KaelenRanger has the same equipped mesh without a clip. KaelenFar is a simpler alternate outfit. |
| Villagers | Characters/Artisans | Ten Master versions with idle clips. Use matching six-second role clips from Animations. Smith means blacksmith, Innkeeper means tavern keeper, Wayfarer means traveling adventurer. |
| Forest | Forest/Gloaming, RoadWardens, Whisperfang, Understory | Gloaming for layered silhouettes, RoadWardens for rooted roadside arches, Whisperfang for variety. Distance versions cover 18 of 22 tree designs and all nine understory meshes. |
| Highlands | Grasslands/HighVale and Sunfield | RollingDowns is a vista mesh. The 8 m rutted path modules, rock outcrops, heather, brush and clumps are independent pieces. |

## Animation and attachment boundaries

The large wolf is a hunched biped based on the named Fire Sword and Water Sword wolf references. The existing ghoul_wolf is a quadruped. Never assign its animation graph directly. The new models have isolated skeletons. Use each model's own clips and check root motion, foot contact, hit timing, joint deformation, ragdoll constraints and physics bodies. Four-legged and spider motion sets are shorter studies. Vesper lacks a complete flight cycle. Blackthorn's sword is integrated into the model.

The source Kaelen rig retains the 53 original joints, inverse binds and hand_r. Interchange generated a separate Unreal skeleton. Test animation compatibility in a duplicate animation blueprint before allowing any shared-skeleton workflow. WardSword and Waystaff have a grip pivot. Confirm socket rotation against gameplay animations. The travel sheath includes a visible hilt. Hide or separate it for drawing. Cloth panels RangerSim and CloakSim are OBJ proxies with CSV pin and wind weights. They are not bound Chaos Cloth simulations. Check cloak, belt and pack intersections in rolls, attacks and stairs.

Work motions were evaluated separately from equipment. They need contact tuning with the actual forge, mortar, table and other props. Do not assume tool grip or foot locks are final. See [character notes](SourceAssets/ArtExpansion/Characters/CLOSE_VIEWS.md), [role motions](SourceAssets/ArtExpansion/Characters/Extras/README.md), [creature notes](SourceAssets/ArtExpansion/Creatures/README.md), [horde](SourceAssets/ArtExpansion/Creatures/Horde/README.md) and [pack](SourceAssets/ArtExpansion/Creatures/Pack/README.md).

## Performance and art direction

| Tier | Starting point for the developer |
| --- | --- |
| Integrated GPU | Start with KaelenFar (36,116 triangles, six slots), a reduced Diremaw variant, Forest/Distance, Far grass and low wind instances. Use hierarchical instancing, cluster culling and streaming. Profile texture memory, skeletal updates and masked foliage overdraw. Exclude unused variants from cooks. |
| Close inspection | KaelenTrail, Defiant, Elder horde, Pack, Artisans, Gloaming, RoadWardens and near swaths. Limit high-detail assets to the foreground. Defiant is 370,380 triangles. Avoid drawing a horde at that cost. |

Distance meshes are selectable alternatives. Automatic LOD chains, scatter rules, runtime switches and Nanite policy are not installed. The base project disables Nanite. Check fallback mesh quality and foliage culling on the target device. The shader and texture variants are documented in [Grasslands](SourceAssets/ArtExpansion/Grasslands/README.md), [Forest](SourceAssets/ArtExpansion/Forest/README.md), [Gloaming](SourceAssets/ArtExpansion/Forest/Gloaming.md) and [blade surfaces](SourceAssets/ArtExpansion/Textures/Sunfield/README.md).

No native-resolution gameplay benchmark was run. The 25–30 FPS goal is unverified. The offscreen camera and static pose tests do not measure frame rate, combat readability or runtime stability.

## Review and gaps

The available references have descriptive titles rather than numbers. The two Wolf Demon combat images guided Defiant's outline, asymmetric arms, horns and open jaw. The original dark coat lost detail. Rime introduced silver guard hairs, then Defiant added a denser coat, revised joints and a threat animation. The Elder and Pack passes changed the helmet, wing membranes, leg profiles, brows, antlers and rib forms. Some joints and muscle groups still look segmented, and repetitive anatomy remains visible on the shared revenant family. Fur uses geometry and surface maps. It needs more natural breakup in close-ups.

Rolling Meadow and Distant Ruins and Wildflower Valley Overlook drove the revised canted roll, flap, strap relief and irregular hem. Hearthhaven Villagers informed the revised faces, headwear, work tools and occupations. The fabric needs more texture variation, the character faces and hands need higher-fidelity sculpting, and some garments still intersect. The ten jobs have six-second loops. A sampled pose is not proof of contact or a clean transition between clips.

The forest and meadow shots exposed squared foliage silhouettes and sparse banks. Gloaming adds narrower spray edges and tiered branches. HighVale adds denser swaths and a contoured vista. The mature tree proportions, ground coverage and grass lighting still need inspection against the final project's lighting and player camera. Thin leaf tips can shimmer. Interchange reported small tangents on some imported meshes, including WitheredGate. Inspect the normal response before locking the materials. No reference-match or final cinematic approval is claimed.

## First pass verification and rebuild

- The local UE 5.9 reload audit opened **1,249 packages**, including 48 skeletal meshes, 88 static meshes, 185 animation sequences, 48 skeletons, 48 physics assets, 354 textures, 472 material instances and six parent materials. No mesh material slots were empty. The audit evaluated each clip at four times and checked for finite bone rotation differences. This is a sampled check, not an exhaustive inspection of every frame.
- The 78 capture files cover multiple review passes. Wildlands uses the project cloud materials, a denser field and a hand_r placement test. The initial group captures and Roster show earlier asset passes. Showcase uses the revised meshes. The first Showcase script queried a single-node time after Sequencer had taken over, causing 20 animation-mode warnings. The time query now runs before Sequencer. Trades captures the occupational tracks. Read the [source register](SourceAssets/ArtExpansion/Licenses/SOURCES.md) before distribution.
- Rebuild instructions are beside each kit. Work from a disposable full copy of the parent project, with Git LFS content present. Python 3.13, NumPy, Pillow and trimesh are authoring dependencies. The rendered game does not execute these scripts. GLBs are editable source meshes with embedded textures. No native ZBrush, Maya or Blender sculpt files are included.
- To rebuild from absent packages in an isolated project, run the Unreal Python scripts under SourceAssets/ArtExpansion/Documentation in order. Use import_art.py, activities.py, finish_art.py, gloaming.py and blades.py. The importer skips populated destinations to protect manual edits. Run a fresh process per script. The commandlet pattern is `UnrealEditor-Cmd.exe <absolute-project.uproject> /Engine/Maps/Entry -run=pythonscript -script=<absolute-script.py> -AllowCommandletRendering -RenderOffscreen -unattended -nop4 -nosound`. Use audit.py to regenerate Unreal.csv. The capture scripts rely on the original project sky materials. Source-only catalog.py and gallery.py run with normal Python.

