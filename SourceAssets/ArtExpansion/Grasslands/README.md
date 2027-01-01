# Sunfield and High Vale

The main references were Rolling Meadow and Distant Ruins, Wildflower Valley Overlook and Sunfield and Ancient Forest Border. The important cues were irregular ochre clumps, silver highlights on tall seed heads, muted olive bases, low pink heather and islands of weathered stone. The first Unreal close-up showed coarse upright strips. HighVale adds finer, longer arcs, local wind differences, mixed dry and olive stems, broad swath geometry and a rolling ground mesh. The terrain is a standalone vista study with an origin on the foreground ridge. Its ground spans about 239 by 206 metres. It has no navigation, landscape layers or authored collision.

## Build

Run highland.py and valley.py independently from this directory with Python 3.13, NumPy, Pillow and trimesh. Both use botany.py and the project texture library. The GLBs carry embedded PBR maps. Forest/check_sunfield.py accepts either GLB path and checks PNGs and triangles. See Textures/Sunfield for the additional 4K blade sources and 1K runtime detail.

## Placement

- Use SF_Oat, Fescue, Sedge and Bent clumps for scatter, Copper, Barley and Olive for larger areas. Near and Far pairs are separate meshes. Use the near swaths sparingly. A single Copper near swath has 25,017 triangles compared with 1,550 for Far. Keep the main wind direction consistent, vary yaw by about 30 degrees and mix widths and scales. The original clumps have modeled blades and seed heads. There are no square grass cards.
- The Sunfield master reads RGB as linear tint and alpha as wind weight. MI_Blade adds the packed tint, roughness and transmission mask and DirectX normals. MI_Sunfield_Low disables deformation and omits surface textures. Setting the strength to zero does not remove the vertex shader code. Budget shader time separately.
- SF_Cartway and SF_Mire extend 800 cm toward negative Y in Unreal and are 320 cm wide. Repeat by translation without changing rotation. These are path strips, not edge-blended terrain. Sink the shoulders into banks and scatter scree and windfall. An early 18.25 mm longitudinal gap was eliminated by phase matching height and averaging endpoint normals.
- Surface checks found no collapsed triangles or UVs, inverted face averages or invalid normals. Thin tips can still alias. The rocks use dominant-axis UV islands with matched vertex normals. Check exposed transitions and collision before placing them in gameplay. Avoid tiling the same large swath across the horizon.
