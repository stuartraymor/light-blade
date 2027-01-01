"""More shapes from the same two generators, so no tree repeats along the trail.

Usage: python build_variants.py <folder>      (needs build_forest.py and build_haunted.py beside it)
Writes models/ExtraTrees.glb: ancient3, ancient4, haunted3, haunted4, each with four levels.
Look at a new seed before using it. Some give ugly trees.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_forest as b
import build_haunted as h
hole = lambda a, y, w, t, z=.62: (a, y, w, t, z)
ANCIENTS = {"ancient3": (331, 41, 2.3, 12, 15.0, -2.8, (2.2, 3.0, .34, 1.10)), "ancient4": (346, 36, 1.7, 9, 15.5, 4.2, None)}
HAUNTED = {
    "haunted3": (667, 32, 2.0, -4.2, [(6.6, .3, 12, .26), (8.4, 3.3, 10, .34), (10.2, 5.2, 9, .45), (12.0, 1.9, 8, .5)],
                 [hole(-.42, 4.9, .22, .38), hole(.30, 5.3, .15, .46), hole(-.05, 2.9, .20, 1.15, .74)], -.24),
    "haunted4": (689, 24, 2.3, 2.2, [(6.8, -.3, 11, .28), (7.2, 2.2, 11, .22), (9.4, 4.0, 8, .5)],
                 [hole(.02, 3.4, .42, .80, .76), hole(.55, 5.6, .16, .34)], .28)}

def ancient(items, name, args):
    b.three(items, name, b.ancient(*args), "DF_Bark", "leaf_old", 2.1, 2.7, sides=80, rings=64, ivy=240, ivytop=9, fern=18)

def haunted(items, name, args):
    tree = h.haunted(*args)
    for lod in range(4):
        items[name + ("" if lod == 0 else "_lod%d" % lod)] = tree.mesh(lod, "DF_Bark", "leaf_old", 1.7, 2.4, tint=.72,
                                                                      beard=("moss", .75, 2.6), ivy=300, ivytop=6., fern=14, inner=.45)

if __name__ == "__main__":
    os.makedirs(b.MD, exist_ok=True); G = {}
    for name, args in ANCIENTS.items(): ancient(G, name, args)
    for name, args in HAUNTED.items(): haunted(G, name, args)
    b.write(os.path.join(b.MD, "ExtraTrees.glb"), G)
