# Monster versions and storage

## Active library

Each of the 53 portraits has three model versions. Use VI for integration review and IV and V for comparison. The current roster contains 347 animation clips. The art worktree is on C under LightBladeArt. Handoff-05 is the transfer folder. Its large binaries share NTFS storage with the worktree. Make a normal copy before editing.

## Preserved dependencies

- The Wolf Demon generators use SK_WolfDemonBeast.glb and SK_WolfDemonBeastII.glb as source inputs. They are excluded from the three-version viewer and from the standard Unreal import.
- M_BestiaryDetail references T_CrownSpiderColonyIII_Hide and T_CrownSpiderColonyIII_Normal. Leave both in their original Colony folders, including when copying just the current roster.
- The individual portrait library, original design images, build scripts, shared materials, textures, animations and skeletons for retained versions remain in the delivery. Older build instructions are historical. Running old generators can recreate retired files.

## Retirement audit

The Unreal asset registry checked 2,206 candidate packages for external hard, soft, searchable and management references in the isolated art project. It found the two shared textures above. The branch retired 2,204 packages, 129 exported GLBs and 262 corresponding review images, totaling 6,992,993,024 logical bytes. Compression, links and local Git LFS objects affect actual disk savings. All 2,595 retired files were tracked, unmodified and backed by local Git LFS objects at commit 8e74fa1. No Git history was pruned.

## Integration boundary

The scan covers this isolated project. Check the receiving project's own maps, data tables, code and soft paths before accepting deletions from a branch merge. If a destination asset still uses a retired package, preserve that package until its references are migrated. A file-copy integration should add the supplied files without deleting unrelated destination content.

The prior Handoff-04 on E is a separate archive. The temporary Pass06 setup folder on E was excluded from the delivery. Older local Handoff, Handoff-02, Handoff-03 and Handoff-04 folders were absent from the C art worktree at inventory time.
