# Light Blade creature integration

## What to open

Start with [MonsterReview.html](MonsterReview.html). Select a subject, compare the full body and face against its individual illustration, or step through earlier models. The right-hand images are UE 5.9 scene captures. The left-hand images are the art targets. Choose Compare with previous to put the prior Unreal build beside the current one. Choose Show reference to restore the illustration. The viewer requires no server or remote resources. Open the GLB in a glTF-compatible DCC for geometry and animation inspection. The [manifest](Monsters.csv) supplies the actual imported mesh paths, including names shortened by Interchange. [Review priorities](MonsterCoverage.md) describe the remaining visual checks per subject.

## Selection

| Source family | Recommended builds | Subjects | First checks |
|---|---|---:|---|
| [Beasts](../Creatures/Beasts/VI/README.md) | BeastVI | 12 | Muzzle volume, foot pads, jaw sockets, masked coat and knuckle overlap |
| [Colony](../Creatures/Colony/README_VI.md) | ColonyVI | 14 | Stride, shell and leg clearance, planted roots and club envelope |
| [Haunted](../Creatures/Haunted/README_VI.md) | HauntVI | 17 | Teeth and socket depth, garment clipping, hold points and antler span |
| [Wyrms](../Creatures/Wyrms/README.md) | WyrmVI | 10 | Jaw arcs, belly contact, wing folds and coil clearance |

The 53 foreground builds total 347 motion clips. Earlier builds provide comparisons. Do not count them as additional species or load every build in a shipping map. The [geometry report](MonsterGeometry.csv) records source section counts, bounds, animation totals and hashes. Source triangles range from 117,728 to 909,654 per featured model. The upper end includes the Wolf Demon's coat. These numbers exclude overdraw, shadows and runtime skinning. No game frame time was measured.

## Material work

The editable material `/Game/LightBlade/ArtExpansion/Materials/Creatures/M_BestiaryDetail` combines the source pigment, vertex tint and normal with a second tiled tangent-space normal and a linear three-channel map. The local hide and bone material instances choose skin, carapace, bark or bone. The mask channels drive cavity shading, roughness and local brightness. Frequency, Relief, Reflection and Dryness can be tuned independently. Open [the texture notes](../Textures/CreatureDetail/README.md) to rebuild the eight maps. Preserve the dedicated wet, eye, metal and hair materials. Preserve vertex color and UV0 during editing or retargeting.

The setup follows Epic's [detail texture workflow](https://dev.epicgames.com/documentation/unreal-engine/adding-detail-textures-to-unreal-engine-materials?lang=en-US) and [PBR material guidance](https://dev.epicgames.com/documentation/unreal-engine/physically-based-materials-in-unreal-engine?lang=en-US). The coats use modeled strands and cards. Epic's [hair rendering overview](https://dev.epicgames.com/documentation/unreal-engine/hair-rendering-and-simulation-in-unreal-engine) explains how this differs from a simulated strand groom. There are no Alembic grooms or runtime groom dependencies in these additions.

## Import and review

1. Merge the supplied content as a unit under `/Game/LightBlade/ArtExpansion`. Keep the four creature directories, Materials/Creatures, Textures/CreatureDetail, skeletons, physics assets and animation packages together. Keep Interchange's original material parents installed. No project map, blueprint, save, input or project settings change is required.
2. Use the mesh and companion skeleton in the same directory. Bone names and joint layouts differ between families and sometimes revisions. Some revised heads are named headII, headIII or headIV. Attach sockets and map retarget chains per skeleton. Fit capsules and collision against the actual game rather than accepting generated physics shapes unchanged.
3. The supplied motions are previews. Match in-place strides to speed, add events and hit windows in the gameplay branch and inspect transition poses. The sixth Colony pass was sampled for contact at every exported key. The support under the bronze snake extends underground by design. Some other bind poses cross the ground, including staff tips, garment hems and coil undersides. Test motion on slopes and use placement offsets or foot constraints per subject.
4. Before spawning crowds, profile on target hardware. Build separate skeletal LODs with joint and material boundaries preserved. Review the silhouette at each screen size, especially finger hooks, antlers, wings and fine hair. The supplied earlier models have different rigs and cannot simply be assigned as LODs. No packaged build, collision gameplay, crowd benchmark or cinematic sign-off is included.
5. For a clean rebuild use the family instructions first. Use the project commandlet pattern in the [main guide](../../../ART_EXPANSION_HANDOFF.md) on an isolated copy. Run import_art.py using ART_ONLY as a comma-separated list of GLB stems. Set ART_NAMES to the chosen foreground stems and run surfaces.py, then menagerie.py for the temporary scene. Run audit.py separately to reload saved packages. Run catalog.py, monster_review.py, check_monsters.py, coverage.py, gallery.py and bestiary.py with Python and Pillow/NumPy to refresh the reports. These scripts are authoring tools only.

All new meshes and detail tiles are procedural project assets. Earlier local Light Blade rigs and generators are reused. Reference images guide silhouette, features and palette. They are not embedded as flat character images. See [the existing source register](../Licenses/SOURCES.md) before external distribution.


## Capture diagnostics

During the first fifth-pass scene load, UE 5.9 reported an FXC failure and intermediate HLSL retry for NiagaraRibbonVertexFactory.ush at line 1174 in the engine debug materials MAT_LevelColorationLitLightmapUV and WireframeMaterial on PCD3D_SM5. The commandlet finished successfully and wrote all 48 views in that batch. These were engine debug materials. No engine shader source was changed. Check wireframe and lightmap debug modes on the target installation before relying on them for review.
