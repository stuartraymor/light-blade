# Beast VI

The twelve BeastVI GLBs are the latest studies of these creatures. The previous [V review](../V/README.md) and the portrait collection informed the changes below. The current meshes still need animation clearance checks, material review and lower-detail meshes for gameplay.

| Subject | Change from BeastV | Check in motion |
|---|---|---|
| Ashen Ridgeback | Narrow muzzle, relaxed jaw, cooler ash-brown eyes and finer cheek hair | Brow and upper canines at maximum opening |
| Bramble Hound | Slimmer snout, reduced eye diameter, amber irises and a finer mane | Clipping around the lower jaw |
| Briar Boar | Lower jaw opening, broader sweep to the tusks and shorter bridge | Tusk roots against upper lip |
| Coal Whelp | Shorter dental arcade and smaller, warmer eyes under a wrinkled bridge | Upper incisors through bite |
| Horned Toad | Wider face and smaller inset eyes with individually raised brow plates | Rim continuity beside the eye |
| Ironhide Monitor | Narrower head, reduced gape, denser scutes and longer orbital ridges | Overlap through the inner neck bend |
| Moorland Bull | Elongated snout and smaller nose pad, with more clearance between jaws | Whiskers against nostrils |
| Ossuary Hound | Extended jaw, midline sagittal crest and darkened bone staining | Crown against the neck |
| Skull Crawler | Short wide arcade and three pairs of fluted cranial ridges | Lower fangs against maxilla |
| Skull Hound | Slender long skull, deeper nasal cavity and smaller eyes | Nose opening at extreme viewing angles |
| Thornback Cat | Less saturated irises, smaller sockets, additional whiskers and finer hair | Whiskers and teeth in snarl |
| Wolf Demon | Horn rows growing from temples, whiskers, shorter facial fur and lighter shoulder tips | Horn roots, mantle overdraw and grooming at the shoulder |

The three skulls have recessed temples and distinct cheek arches. All eleven quadrupeds use warmer and cooler pigment variation in the embedded albedo. The fur uses mesh strips with a darker root and lighter tips. Strips retain skin weights, with no dynamic simulation. The wolf uses the earlier embedded maps with added vertex shading.

## Rebuild

From Beasts with Python 3, NumPy and Pillow, run `python VI/build.py SkullCrawler` or replace the name with the desired quadruped. The wolf uses `python VI/wolf.py`. Preserve IV surface, limb and gait helpers and SK_WolfDemonBeastII.glb, which supplies the wolf rig and base mesh. Run `python verify.py` for structural validation of all exports. The motion clips remain in place and use the existing joint layouts.
