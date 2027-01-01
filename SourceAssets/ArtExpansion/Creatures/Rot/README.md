# Corpse variants

These additional skeletal meshes build on Hart Warden and Griever Hollow in the adjacent Revenants folder. They share the source bind hierarchy. The first clip is the corresponding standalone action from Revenants/Actions, followed by all eight original motion tests.

| Export | Triangles | Skeleton | First action |
|---|---:|---:|---|
| SK_HartBlight | 208,166 | 29 joints | A_HartWarden_Gore |
| SK_GrieverRot | 186,432 | 29 joints | A_GrieverHollow_Stumble |

The Antlered Forest Horror and Graveyard Revenant reference images informed the matted hair, exposed muscle tissue and elongated hooked fingers. Hair bundles follow asymmetric paths attached at the scalp. Muscular tears, connective cords, connective tissue below the ribs and jaw, and distinct finger hooks are modeled. Fourteen-direction ambient occlusion, dried blood staining and joint grime are baked into vertex colors. Albedo, normal and ORM maps are embedded at 2048. Preserve COLOR_0 and use moderate roughness on exposed tissue.

Run python build.py Hart or python build.py Griever from this directory using Python 3, NumPy and Pillow. Keep the sibling Revenants directory in place for shared source modules and exported actions. The project-generated geometry and motion use no external files beyond this authored set. Run python verify.py to check weights, normals, accessor references and all nine animation samplers. Both models pass these source tests.

Prioritize solo close-up shots. The extra geometry needs lower LODs for hordes. Long hooks, clumped hair and loose tissue need intersection checks in action poses. No custom collision or physical simulation is configured.
