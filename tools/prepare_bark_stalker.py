"""Run with Python to sculpt the supplied bark spider, then with UE to import it.

The variant keeps the bind matrices, joint names, skin weights, mesh topology,
material slots and foot contacts of the original. Distances here are glTF metres.
"""
import json
import math
import struct
from pathlib import Path


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def delta(a, b):
    return tuple(x-y for x, y in zip(a, b))


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def normal(v):
    length = math.hypot(*v)
    return tuple(x/length for x in v) if length > 1.e-12 else v


def sculpt(project):
    source = project / "SourceAssets/samples/monsters/spiders/bark_spider.glb"
    output = project / "SourceAssets/derived/bark_stalker.glb"
    raw = source.read_bytes()
    magic, version, size, length, kind = struct.unpack_from("<4sIII4s", raw)
    assert (magic, version, size, kind) == (b"glTF", 2, len(raw), b"JSON")
    doc = json.loads(raw[20:20+length])
    data = bytearray(raw[28+length:])
    assert len(data) == struct.unpack_from("<I", raw, 20+length)[0]

    def layout(index):
        accessor = doc["accessors"][index]
        view = doc["bufferViews"][accessor["bufferView"]]
        count = {"SCALAR":1, "VEC3":3, "VEC4":4, "MAT4":16}[accessor["type"]]
        fmt = struct.Struct("<" + str(count) + {5121:"B", 5123:"H", 5126:"f"}[accessor["componentType"]])
        assert "sparse" not in accessor and view.get("byteStride", fmt.size) == fmt.size
        return fmt, view.get("byteOffset", 0)+accessor.get("byteOffset", 0), accessor["count"]

    def read(index):
        fmt, offset, count = layout(index)
        return list(fmt.iter_unpack(data[offset:offset+count*fmt.size]))

    def write(index, values):
        fmt, offset, count = layout(index)
        assert count == len(values)
        for i, row in enumerate(values):
            assert all(map(math.isfinite, row))
            fmt.pack_into(data, offset+i*fmt.size, *row)

    skin, = doc["skins"]
    joints = [doc["nodes"][i]["name"] for i in skin["joints"]]
    bind = {}
    for name, matrix in zip(joints, read(skin["inverseBindMatrices"])):
        # Inverse of an orthonormal bind transform, column-major storage.
        bind[name] = tuple(-dot(matrix[4*i:4*i+3], matrix[12:15]) for i in range(3))
    segments = {}
    for joint in joints:
        for part, child in (("coxa","femur"), ("femur","tibia"), ("tibia","tarsus")):
            if joint.startswith(part):
                axis = delta(bind[joint.replace(part, child)], bind[joint])
                segments[joint] = part, bind[joint], axis, dot(axis, axis)
    assert len(segments) == 24

    for mesh in doc["meshes"]:
        primitive, = mesh["primitives"]
        material = doc["materials"][primitive["material"]]["name"]
        if material != "lbm_chitin":
            continue
        attrs = primitive["attributes"]
        points = read(attrs["POSITION"])
        paint = read(attrs["COLOR_0"])
        normals = read(attrs["NORMAL"])
        ids = read(attrs["JOINTS_0"])
        assert all(w[0] > .999 for w in read(attrs["WEIGHTS_0"]))
        changed = set()
        widths = {}
        for i, point in enumerate(points):
            bone = joints[ids[i][0]]
            x, y, z = point
            # Correlated oxblood patches over a graphite shell. Keep pigment
            # anchored to the bind surface during the gait and attacks.
            oxidation = math.sin(19*x+13*y-7*z)*math.sin(14*y+18*z)
            mottling = math.cos(x*71-y*47+z*39)*math.sin(y*53+x*25)
            value = .81 + .32*oxidation + .21*mottling
            if bone in segments:
                part, origin, axis, square = segments[bone]
                offset = delta(point, origin)
                t = dot(offset, axis)/square
                radial = tuple(o-t*a for o, a in zip(offset, axis))
                # Pinch the shaft, preserving the socket around each hinge.
                # Compress the original bowed centreline with the shell.
                u = min(1., max(0., t))
                ends = abs(2*u-1.)**4
                if part == "tibia":
                    scale = .565-.14*u+.34*ends
                elif part == "femur":
                    scale = .62-.11*u+.29*ends
                else:
                    scale = .75+.12*ends
                points[i] = tuple(p+(scale-1)*r for p, r in zip(point, radial))
                changed.add(i)
                if .32 < t < .68:
                    widths.setdefault(part, []).append(scale)
                value *= 1.-.29*ends
            elif bone.startswith("tarsus"):
                # Curve inward from the ankle but keep the actual tips fixed.
                u = min(1., max(0., y/bind[bone][1]))
                factor = .22*math.sin(math.pi*u)**2
                points[i] = (x+factor*(bind[bone][0]-x), y, z+factor*(bind[bone][2]-z))
                changed.add(i)
            r, g, b = paint[i]
            paint[i] = (r*value*.81, g*value*.71, b*value*1.09)

        # Rebuild area-weighted normals for the reshaped rigid segments.
        accum = [[0., 0., 0.] for _ in points]
        indices = iter(k for k, in read(primitive["indices"]))
        for a, b, c in zip(indices, indices, indices):
            if a not in changed and b not in changed and c not in changed:
                continue
            face = cross(delta(points[b], points[a]), delta(points[c], points[a]))
            for i in (a, b, c):
                for j in range(3):
                    accum[i][j] += face[j]
        for i in changed:
            if math.hypot(*accum[i]) > 1.e-12:
                normals[i] = normal(accum[i])
        write(attrs["POSITION"], points)
        write(attrs["NORMAL"], normals)
        write(attrs["COLOR_0"], paint)
        pos = doc["accessors"][attrs["POSITION"]]
        coords = list(zip(*read(attrs["POSITION"])))
        pos["min"], pos["max"] = list(map(min, coords)), list(map(max, coords))
        assert len(changed) > 7000
        print("Reshaped", len(changed), "vertices. Midshaft radius ratios:",
              {part: round(sum(a)/len(a), 3) for part, a in widths.items()})
        break
    else:
        raise ValueError("Missing chitin section")
    for group in ("meshes", "nodes", "skins"):
        for obj in doc[group]:
            if "name" in obj and obj["name"] not in joints:
                obj["name"] = obj["name"].replace("bark_spider", "bark_stalker")
    encoded = json.dumps(doc, separators=(",", ":")).encode()
    encoded += b" "*(-len(encoded) % 4)
    header = struct.pack("<4sIII4s", magic, version, 28+len(encoded)+len(data), len(encoded), kind)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(header + encoded + struct.pack("<I4s", len(data), b"BIN\0") + data)
    return output


def import_variant(u, path):
    dest = "/Game/LightBlade/Trial/Creatures/bark_stalker"
    expected = dest + "/bark_stalker/SkeletalMeshes/bark_stalker"
    pipeline = u.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    pipeline.get_editor_property("mesh_pipeline").set_editor_property(
        "combine_skeletal_meshes_behavior", u.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
    stack = u.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)
    stack.add_pipeline(u.load_asset("/Interchange/Pipelines/DefaultGLTFPipeline"))
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = dest
    task.automated = task.save = task.replace_existing = True
    task.options = stack
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = u.load_asset(expected)
    assert isinstance(mesh, u.SkeletalMesh), task.imported_object_paths
    u.log("Imported " + mesh.get_path_name())


if __name__ == "__main__":
    try:
        import unreal
    except ImportError:
        print(sculpt(Path(__file__).resolve().parents[1]))
    else:
        root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
        import_variant(unreal, sculpt(root))
