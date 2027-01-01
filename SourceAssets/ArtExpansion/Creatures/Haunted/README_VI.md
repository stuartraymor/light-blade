# HauntVI

This sixth pass revises all 17 enemies against the individual paintings and fifth Unreal captures. Use `python -B build_vi.py` beside the previous scripts with NumPy and Pillow installed. Supply a space-separated subset of the roster keys to rebuild individual meshes. Keep the sibling Revenants generator. Run `python -B verify.py` for structural validation. HauntVI files retain headIV and the other IV joint identifiers. New bind offsets mean each model needs its own corresponding skeleton.

| Family | Visible revisions | Inspect during motion |
|---|---|---|
| Antlered Forest Horror, Antlered Lord, Antlered Horror, Mossbound Elk Horror | Reduced skull length and vault height independently of the preserved antler spread. Lifted nasal angle, closer jaws and more finely split mane edges. | Look for cheek and tooth overlap while roaring. Check the longest antlers against branches. |
| Chained Pale Ghoul, Graveyard Revenant, Hooded Scythe Revenant, Spineback Corpse Crawler | Narrower head profiles, extended lateral hand reach, reduced gape, asymmetric vein coloration and exposed temporal tendons. | Check chain clearance, finger planting and hood edges. |
| Vesper Flight, Winged Gargoyle | Broader wing silhouette, raised outer rays, reduced skull scale, cheek spurs and finer shoulder hair. | Inspect membrane stretch through the full wing cycle. |
| Ruin Skulker, Lantern Imp | Long and short muzzle variants with leaner torsos, flared temple spines, more deeply shaded eyes and less exposed jaw tissue. | Check fangs during the bite windup and hand clearance. |
| Corrupted Knight, Lantern Warden, Marching Axeman | Reduced helmet bulk by role, separate sculpted cheek vents, rivets and broken highlights on steel. | Check helmet and shoulder overlap, especially when lifting a weapon. |
| Forest Sorcerer, Veiled Ruin Wraith | Slender builds, narrower head silhouettes, irregular garment folds and ragged edge fibers. | Check the hem, beard and veil when turning. |

The painted surface variation combines bind-space vertex color, chromatic hide textures and local roughness noise. Guard hairs are double-sided polygon strips inheriting skin weights at their roots. Hair and cloth have no independent dynamics. These remain stylized sculpt studies with fixed expressions. Preserve UV0, skin weights, vertex colors, face winding and texture assignments. Profile hair overdraw and skeletal costs before close combat integration.
