# Haunted creatures

The 17 files here are procedural 3D interpretations of the matching PNGs in Reference Art/Monsters/Individual Portraits. Remove SK_ and Haunt, then ignore spaces to match a portrait. The source images guided shapes, colors and equipment. They are not projected onto the meshes.

## Rebuild and check

Use Python with NumPy and Pillow from this directory. The sibling Revenants directory must remain available for anatomy.py, armor.py and revenants.py. The workshop adapts the project's Revenants mesh builder, Elder detailing, validation and Diremaw movement code. No external meshes, mocap or textures were added.

~~~powershell
python -B build.py ForestSorcerer
python -B -c "import subprocess,sys,sculpt; [subprocess.run([sys.executable,'-B','build.py',name],check=True) for name in sculpt.roster]"
python -B verify.py
~~~

The first command rebuilds one role. The second rebuilds all 17 in sequence. The third decodes exported buffers and checks skin weights, normals, indices, clip timing, rotation lengths and embedded texture count.

## Use

Import each file with its own skeleton and animations. Each contains one mesh, 29 to 36 joints and eight in-place clips. Source bind space is metres with Y up and Z forward. Keep vertex colors. Multiply the embedded Hide texture by linear COLOR_0. ORM channels are occlusion, roughness and metallic. Use the scalar metallic factor for steel. Normals follow the glTF tangent convention. Use emissiveFactor for the glow section. The glow geometry does not light the scene by itself.

The role table in sculpt.py sets the anatomical family, proportion scale and emissive color. Edit finish for the staff, facial details, tails and posture. Edit costume for antlers, trophies, growths, chain, cowl and scythe. Edit court for weapons, armor, wings and trailing cloth. foundation.py adds the family details before these passes.

## Review before gameplay

These are dense look-development sources, with overlapping sculpted parts and no authored LOD chain, physics or collision. The eight movement tracks share a creature-family motion template with translations scaled to hip height. They are not bespoke spellcasting or weapon choreography. Assess foot contact, equipment clearance, cloak intersections and wing arcs on the imported rigs before combat use. The extra crawler limbs follow the chest without independent gait keys. The wraith hides its lower legs beneath the trailing veil. GLB checks do not establish Unreal shading or animation quality.

## Second pass

The 17 additional HauntII outputs are separate higher-detail revisions. The 17 Haunt originals remain available for comparison. Run the rebuild commands above with build_ii.py in place of build.py to generate the second pass. Each II file uses its own mesh, node, material, texture and clip names. The skeleton hierarchy retains the same ordering but bone names also have the II suffix. Do not assign the original skeleton without remapping. The same verifier reads both generations.

The second pass revises jaw and tail construction for the two imps, clothes and face for the sorcerer, antler branching and trophy strands for the four forest horrors, equipment and armor for the guards, hood and scythe for the reaper, and silhouettes of the winged pair. AntleredForestHorror, GraveyardRevenant and VeiledRuinWraith intentionally omit their eye glow material in pass II. The shared motion and gameplay limitations above still apply.

## Third pass

Four new HauntIII files address the close shots of GraveyardRevenant, ChainedPaleGhoul, HoodedScytheRevenant and SpinebackCorpseCrawler. Run python -B build_iii.py GraveyardRevenant or substitute any of the other three names. Then run python -B verify.py. The new cranial.py stage rebuilds the head and jaw after the second pass, preserves the reaper's hood and replaces the old bright eyes with recessed dark sockets. Skull and jaw geometry use a local coordinate system about the head pivot. Fractures follow the sculpted surface, with separate material sections for bone, gums and strands as needed. All III nodes and clips have distinct names. Retarget before sharing an earlier skeleton.

## Fourth pass

All 17 HauntIV variants rebuild from build_iv.py and resolve.py. Use the initial batch command with build_iv.py in place of build.py. The Python process builds each source role in memory, including the second pass and the third-pass skull where applicable. The earlier GLBs are never opened during generation. Each new rig includes headIV and role-specific clip names. The exporter selects unsigned 16-bit indices for sections below 65,536 vertices and unsigned 32-bit indices for larger sections.

This pass revises hand proportions, wrapped grips, neck insertions, layered tendons, skin weathering, skull planes, antlered mantles, visor profiles, belts, boots and torn clothing depending on the design. Mesh sections keep their established suffixes for material routing. The full IV set totals 216,278,988 bytes. Structural validation alone does not guarantee pose clearance or shader matching. Verify moving jaw, grip and weapon contact, clip playback and material bindings in the engine.

### HauntIV portrait review

Compared the full-body and face captures in Documentation/Captures/Menagerie with the matching individual monster PNGs. These notes describe the visible differences in those frames. The last column recommends one sculpt change per model.

| Creature | Visible difference from portrait | First sculpt change |
| --- | --- | --- |
| Antlered Forest Horror | The antlers rise in a narrow fork above a long, hooked muzzle. The portrait's crown spreads well past the shoulders. | Widen the main beams and turn the thinner outer tines upward. |
| Antlered Horror | The pelt ends abruptly at the shoulders. Bare, smooth thighs replace the portrait's shaggy hindquarters. | Layer tapered locks from the hips down the outer thighs and hocks. |
| Antlered Lord | The upright rib cage and narrow shoulders lack the heavy, hunched mantle of the moonlit figure. | Build a raised mass of neck and shoulder muscle beneath the mane. |
| Chained Pale Ghoul | Its small hanging hands and short reach lose the portrait's broad, weight-bearing forequarters. | Lengthen the forearms and spread the palm pads into a load-bearing hand. |
| Corrupted Knight | Ribs of gold trim cross a smooth breastplate where the portrait shows overlapping, battered iron. | Rebuild the cuirass as overlapping plates with thick, chipped rims. |
| Forest Sorcerer | The lower robe hangs as one smooth bell. The portrait has a split front with armored panels beneath. | Separate the robe fronts around a stepped, pointed center panel. |
| Graveyard Revenant | A straight curtain of dark hair hides the chest, while the portrait exposes twisted ribs beneath patchy locks. | Break the hair into sparse, uneven clumps that frame the sternum. |
| Hooded Scythe Revenant | The hood forms a thick rolled tube above the skull and trails into rope-like strands. | Sculpt a thin cloth shell with a torn edge folding across the shoulders. |
| Lantern Imp | The smooth forehead and broad, even grin overpower the small pinched snout of the portrait. | Narrow the upper jaw and pull the muzzle into wrinkled nasal folds. |
| Lantern Warden | The short waist fringe exposes most of the legs. Long flared plates cover the hips in the portrait. | Extend articulated hip plates in overlapping rows to mid-thigh. |
| Marching Axeman | Straight rows of shoulder spikes flare sideways like combs. The portrait has compact layered pauldrons. | Replace the spike rows with stepped shoulder plates and a few irregular points. |
| Mossbound Elk Horror | The antler hangings form evenly spaced vertical strings of bright bones. The portrait has draped moss and scattered trophies. | Build sagging, branching moss clumps with uneven gaps around the trophies. |
| Ruin Skulker | The high chest and pinched waist interrupt the long arched back and powerful haunches of the portrait. | Extend the rib cage into a continuous curved spine rising toward the pelvis. |
| Spineback Corpse Crawler | The extra limbs descend behind the main arms as thin rods, unlike the small clawed arms beneath the portrait's chest. | Rebuild the accessory arms with forward elbows and separate hooked fingers under the ribs. |
| Veiled Ruin Wraith | The bright projecting jaw and exposed teeth read as a skull. The portrait retains sunken cheeks and a stretched mouth. | Wrap the cheekbones and lower jaw in a continuous gaunt facial surface. |
| Vesper Flight | The wing membranes fan out in straight pleats with shallow edges. The airborne portrait has deep scallops between long wing fingers. | Lengthen the wing fingers and bow the trailing edges inward between them. |
| Winged Gargoyle | The close-up shows a broad blunt face and level tooth line. The portrait has an elongated, downward-pointing muzzle. | Taper the nasal bridge and angle the upper dental arch down into the snout. |
