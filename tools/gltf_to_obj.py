"""Convert a Khronos glTF 2.0 model (external .bin) into a Wavefront OBJ + MTL.

Handles the subset of glTF that Poly Haven publishes: one scene, non-interleaved
POSITION / NORMAL / TEXCOORD_0 accessors, triangle indices, and multiple
materials per mesh. Anything outside that subset is rejected loudly instead of
being silently mis-converted, because a quietly wrong mesh is far harder to
debug inside the renderer than a clear error here.

Two details that matter for texture correctness:

* glTF puts UV (0, 0) at the top-left of the image; OBJ (and OpenGL) put it at
  the bottom-left. --flip-v (the default) writes vt in OBJ convention so the
  renderer can sample with y = (1 - v) * height against a top-row-first image.
* Each material's diffuse texture is copied next to the OBJ and referenced from
  the MTL with map_Kd, so a model with several materials keeps them separate.
  If a diffuse texture has a matching ``*_alpha_*`` sidecar (Poly Haven ships
  transparency for glass/flame as a separate grayscale map), the two are
  composited into an RGBA PNG next to the diffuse copy and the MTL points at it.

Usage:
    python gltf_to_obj.py <model_dir> <output_dir> --name NAME [--flip-v|--no-flip-v]
"""

from __future__ import annotations

import argparse
import base64
import json
import pathlib
import shutil
import struct
import sys

COMPONENT_FORMAT = {
    5120: ("b", 1),  # BYTE
    5121: ("B", 1),  # UNSIGNED_BYTE
    5122: ("h", 2),  # SHORT
    5123: ("H", 2),  # UNSIGNED_SHORT
    5125: ("I", 4),  # UNSIGNED_INT
    5126: ("f", 4),  # FLOAT
}

TYPE_COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

PRIMITIVE_MODE_TRIANGLES = 4

IDENTITY = [1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0]


class ConvertError(Exception):
    pass


def read_accessor(gltf: dict, buffers: list[bytes], index: int) -> list[tuple]:
    accessor = gltf["accessors"][index]
    if accessor.get("sparse"):
        raise ConvertError("sparse accessors are not supported")

    component_type = accessor["componentType"]
    if component_type not in COMPONENT_FORMAT:
        raise ConvertError(f"unsupported componentType {component_type}")
    fmt, size = COMPONENT_FORMAT[component_type]

    count = accessor["count"]
    width = TYPE_COUNT[accessor["type"]]
    view = gltf["bufferViews"][accessor["bufferView"]]

    if view.get("byteStride") not in (None, width * size):
        raise ConvertError("interleaved buffer views are not supported")

    buffer = buffers[view.get("buffer", 0)]
    base = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    stride = view.get("byteStride") or width * size

    return [
        struct.unpack_from("<" + fmt * width, buffer, base + i * stride)
        for i in range(count)
    ]


def load_buffers(gltf: dict, model_dir: pathlib.Path) -> list[bytes]:
    buffers = []
    for entry in gltf.get("buffers", []):
        uri = entry.get("uri")
        if uri is None:
            raise ConvertError("buffer without uri requires a GLB container")
        if uri.startswith("data:"):
            header, _, payload = uri.partition(",")
            if ";base64" not in header:
                raise ConvertError("only base64 data URIs are supported")
            buffers.append(base64.b64decode(payload))
        else:
            buffers.append((model_dir / uri).read_bytes())
    return buffers


def node_world_transforms(gltf: dict) -> dict[int, list[float]]:
    nodes = gltf.get("nodes", [])
    transforms: dict[int, list[float]] = {}

    def mat_mul(a: list[float], b: list[float]) -> list[float]:
        out = [0.0] * 16
        for col in range(4):
            for row in range(4):
                out[col * 4 + row] = sum(a[k * 4 + row] * b[col * 4 + k] for k in range(4))
        return out

    def local_matrix(node: dict) -> list[float]:
        if "matrix" in node:
            return list(node["matrix"])
        t = node.get("translation", [0.0, 0.0, 0.0])
        r = node.get("rotation", [0.0, 0.0, 0.0, 1.0])
        s = node.get("scale", [1.0, 1.0, 1.0])
        x, y, z, w = r
        rot = [
            1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0.0,
            2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0.0,
            2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0.0,
            0.0, 0.0, 0.0, 1.0,
        ]
        scale = [s[0], 0.0, 0.0, 0.0, 0.0, s[1], 0.0, 0.0, 0.0, 0.0, s[2], 0.0, 0.0, 0.0, 0.0, 1.0]
        trans = [1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, t[0], t[1], t[2], 1.0]
        return mat_mul(mat_mul(trans, rot), scale)

    def walk(index: int, parent: list[float]) -> None:
        node = nodes[index]
        world = mat_mul(parent, local_matrix(node))
        if "mesh" in node:
            transforms.setdefault(node["mesh"], world)
        for child in node.get("children", []):
            walk(child, world)

    default_scene = gltf.get("scene", 0)
    scenes = gltf.get("scenes", [])
    roots = (
        scenes[default_scene]["nodes"]
        if default_scene < len(scenes) and scenes
        else list(range(len(nodes)))
    )
    for root in roots:
        walk(root, IDENTITY)
    return transforms


def transform_point(m: list[float], v: tuple) -> tuple:
    x, y, z = v
    return (
        m[0] * x + m[4] * y + m[8] * z + m[12],
        m[1] * x + m[5] * y + m[9] * z + m[13],
        m[2] * x + m[6] * y + m[10] * z + m[14],
    )


def transform_normal(m: list[float], n: tuple) -> tuple:
    # These assets only carry rigid transforms plus uniform scale, so the linear
    # part works as the inverse transpose up to the normalization below.
    x, y, z = n
    nx = m[0] * x + m[4] * y + m[8] * z
    ny = m[1] * x + m[5] * y + m[9] * z
    nz = m[2] * x + m[6] * y + m[10] * z
    length = (nx * nx + ny * ny + nz * nz) ** 0.5
    if length == 0.0:
        return (0.0, 0.0, 0.0)
    return (nx / length, ny / length, nz / length)


def material_texture_map(gltf: dict, model_dir: pathlib.Path) -> dict[int, dict]:
    """Map material index -> {name, diffuse_source, alpha_mode, base_color}."""
    images = gltf.get("images", [])
    textures = gltf.get("textures", [])
    out: dict[int, dict] = {}
    for index, material in enumerate(gltf.get("materials", [])):
        pbr = material.get("pbrMetallicRoughness", {})
        entry = {
            "name": material.get("name") or f"material_{index}",
            "diffuse": None,
            "alpha_mode": material.get("alphaMode", "OPAQUE"),
            "base_color": pbr.get("baseColorFactor", [1.0, 1.0, 1.0, 1.0]),
            "metallic": pbr.get("metallicFactor", 1.0),
            "roughness": pbr.get("roughnessFactor", 1.0),
        }
        base_texture = pbr.get("baseColorTexture")
        if base_texture is not None:
            texture = textures[base_texture["index"]]
            source = texture.get("source")
            if source is not None:
                uri = images[source].get("uri")
                if uri and not uri.startswith("data:"):
                    entry["diffuse"] = model_dir / uri
        out[index] = entry
    return out


def find_alpha_sidecar(diffuse: pathlib.Path) -> pathlib.Path | None:
    """Locate the opacity map that belongs to a diffuse texture, if any.

    Poly Haven names the pair ``<prefix>_diff_<res>.<ext>`` and
    ``<prefix>_alpha_<res>.png`` in the same folder.
    """
    marker = "_diff_"
    stem = diffuse.stem
    if marker not in stem:
        return None
    prefix, _, resolution = stem.partition(marker)
    for candidate in sorted(diffuse.parent.glob(f"{prefix}_alpha_{resolution}.*")):
        if candidate.suffix.lower() in (".png", ".jpg", ".jpeg", ".tif", ".tiff"):
            return candidate
    return None


def composite_rgba(diffuse: pathlib.Path, alpha_file: pathlib.Path, target: pathlib.Path) -> None:
    """Combine an RGB diffuse map with a grayscale opacity map into RGBA PNG."""
    try:
        from PIL import Image
    except ImportError as error:  # pragma: no cover - environment dependent
        raise ConvertError(
            "Pillow is required to composite *_alpha_* sidecars; install pillow"
        ) from error

    with Image.open(diffuse) as rgb_image, Image.open(alpha_file) as alpha_image:
        rgb = rgb_image.convert("RGB")
        if alpha_image.mode in ("LA", "RGBA", "PA"):
            # split() returns luminance and alpha for LA; luminance carries the
            # actual opacity in Poly Haven's exported maps.
            opacity = alpha_image.split()[0]
        else:
            opacity = alpha_image.convert("L")
        if opacity.size != rgb.size:
            raise ConvertError(
                f"alpha map {alpha_file.name} size {opacity.size} does not match "
                f"diffuse {diffuse.name} size {rgb.size}"
            )
        rgba = Image.merge("RGBA", (*rgb.split(), opacity))
        target.parent.mkdir(parents=True, exist_ok=True)
        rgba.save(target)


def convert(
    model_dir: pathlib.Path,
    output_dir: pathlib.Path,
    name: str | None,
    flip_v: bool,
) -> dict:
    gltf_files = sorted(model_dir.glob("*.gltf"))
    if len(gltf_files) != 1:
        raise ConvertError(f"expected exactly one .gltf in {model_dir}, found {len(gltf_files)}")

    gltf = json.loads(gltf_files[0].read_text(encoding="utf-8"))
    if gltf.get("extensionsRequired"):
        raise ConvertError(f"required extensions not supported: {gltf['extensionsRequired']}")

    buffers = load_buffers(gltf, model_dir)
    world = node_world_transforms(gltf)
    materials = material_texture_map(gltf, model_dir)

    model_name = name or model_dir.name
    texture_dir_name = f"{model_name}_textures"
    output_dir.mkdir(parents=True, exist_ok=True)
    texture_dir = output_dir / texture_dir_name

    positions: list[tuple] = []
    normals: list[tuple] = []
    uvs: list[tuple] = []
    # material index -> list of triangles expressed as vertex indices
    groups: dict[int, list[tuple[int, int, int]]] = {}
    warnings: list[str] = []

    def transform_uv(uv: tuple) -> tuple:
        return (uv[0], 1.0 - uv[1]) if flip_v else (uv[0], uv[1])

    for mesh_index, mesh in enumerate(gltf.get("meshes", [])):
        matrix = world.get(mesh_index, IDENTITY)
        for primitive in mesh["primitives"]:
            mode = primitive.get("mode", PRIMITIVE_MODE_TRIANGLES)
            if mode != PRIMITIVE_MODE_TRIANGLES:
                raise ConvertError(f"primitive mode {mode} is not TRIANGLES")
            if "targets" in primitive:
                raise ConvertError("morph targets are not supported")

            attributes = primitive["attributes"]
            if "POSITION" not in attributes:
                raise ConvertError("primitive without POSITION")

            base = len(positions)
            for value in read_accessor(gltf, buffers, attributes["POSITION"]):
                positions.append(transform_point(matrix, value))

            has_normal = "NORMAL" in attributes
            if has_normal:
                for value in read_accessor(gltf, buffers, attributes["NORMAL"]):
                    normals.append(transform_normal(matrix, value))
            else:
                warnings.append(f"mesh '{mesh.get('name', mesh_index)}' has no NORMAL attribute")

            has_uv = "TEXCOORD_0" in attributes
            if has_uv:
                for value in read_accessor(gltf, buffers, attributes["TEXCOORD_0"]):
                    uvs.append(transform_uv(value))

            if "indices" in primitive:
                indices = [v[0] for v in read_accessor(gltf, buffers, primitive["indices"])]
            else:
                indices = list(range(len(positions) - base))

            if len(indices) % 3 != 0:
                raise ConvertError(f"index count {len(indices)} is not a multiple of 3")

            material_index = primitive.get("material", -1)
            bucket = groups.setdefault(material_index, [])
            for i in range(0, len(indices), 3):
                bucket.append(
                    (base + indices[i], base + indices[i + 1], base + indices[i + 2])
                )

    if not positions or not groups:
        raise ConvertError("no geometry produced")

    # Copy diffuse textures and build the material list actually used.
    texture_dir_created = False
    material_records: list[dict] = []
    for material_index in sorted(groups):
        info = materials.get(
            material_index,
            {
                "name": f"material_{material_index}" if material_index >= 0 else "default",
                "diffuse": None,
                "alpha_mode": "OPAQUE",
                "base_color": [1.0, 1.0, 1.0, 1.0],
                "metallic": 0.0,
                "roughness": 1.0,
            },
        )
        record = {
            "index": material_index,
            "name": info["name"],
            "alpha_mode": info["alpha_mode"],
            "base_color": info["base_color"],
            "metallic": info["metallic"],
            "roughness": info["roughness"],
            "texture": None,
            "triangles": len(groups[material_index]),
        }
        if info["diffuse"] is not None:
            if not texture_dir_created:
                texture_dir.mkdir(parents=True, exist_ok=True)
                texture_dir_created = True
            target = texture_dir / info["diffuse"].name
            alpha_file = find_alpha_sidecar(info["diffuse"])
            if alpha_file is not None:
                target = target.with_name(f"{info['diffuse'].stem}_rgba.png")
                composite_rgba(info["diffuse"], alpha_file, target)
                record["alpha_mode"] = "BLEND"
                record["texture"] = f"{texture_dir_name}/{target.name}"
                record["composited_alpha"] = alpha_file.name
            else:
                shutil.copyfile(info["diffuse"], target)
                record["texture"] = f"{texture_dir_name}/{target.name}"
        else:
            warnings.append(f"material '{info['name']}' has no baseColorTexture")
        material_records.append(record)

    obj_path = output_dir / f"{model_name}.obj"
    mtl_path = output_dir / f"{model_name}.mtl"

    tri_total = sum(len(v) for v in groups.values())
    header = [
        f"# Converted from {gltf_files[0].name} by gltf_to_obj.py",
        f"# vertices={len(positions)} normals={len(normals)} uvs={len(uvs)} triangles={tri_total}",
        f"# uv_origin={'bottom-left (v flipped from glTF)' if flip_v else 'top-left (glTF native)'}",
        f"# materials={len(material_records)}",
    ]
    header.extend(f"# WARNING: {w}" for w in warnings)

    lines = list(header)
    lines.append(f"mtllib {mtl_path.name}")
    lines.append(f"o {model_name}")
    for p in positions:
        lines.append(f"v {p[0]:.6f} {p[1]:.6f} {p[2]:.6f}")
    for t in uvs:
        lines.append(f"vt {t[0]:.6f} {t[1]:.6f}")
    for n in normals:
        lines.append(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}")

    has_normal = len(normals) > 0
    has_uv = len(uvs) > 0
    for record in material_records:
        lines.append(f"usemtl {record['name']}")
        lines.append("s 1")
        for a, b, c in groups[record["index"]]:
            if has_uv and has_normal:
                lines.append(f"f {a+1}/{a+1}/{a+1} {b+1}/{b+1}/{b+1} {c+1}/{c+1}/{c+1}")
            elif has_normal:
                lines.append(f"f {a+1}//{a+1} {b+1}//{b+1} {c+1}//{c+1}")
            elif has_uv:
                lines.append(f"f {a+1}/{a+1} {b+1}/{b+1} {c+1}/{c+1}")
            else:
                lines.append(f"f {a+1} {b+1} {c+1}")

    obj_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    mtl_lines = ["# Material list generated by gltf_to_obj.py"]
    for record in material_records:
        r, g, b = record["base_color"][:3]
        mtl_lines.extend(
            [
                f"newmtl {record['name']}",
                f"Ka 1.000 1.000 1.000",
                f"Kd {r:.3f} {g:.3f} {b:.3f}",
                "Ks 0.250 0.250 0.250",
                "Ns 32.0",
                f"d {1.0 if record['alpha_mode'] == 'OPAQUE' else 0.5:.3f}",
                "illum 2",
            ]
        )
        if record["texture"]:
            mtl_lines.append(f"map_Kd {record['texture']}")
        mtl_lines.append("")
    mtl_path.write_text("\n".join(mtl_lines) + "\n", encoding="utf-8")

    xs = [p[0] for p in positions]
    ys = [p[1] for p in positions]
    zs = [p[2] for p in positions]
    return {
        "name": model_name,
        "vertices": len(positions),
        "normals": len(normals),
        "uvs": len(uvs),
        "triangles": tri_total,
        "materials": material_records,
        "warnings": warnings,
        "bbox_min": (min(xs), min(ys), min(zs)),
        "bbox_max": (max(xs), max(ys), max(zs)),
        "obj_bytes": obj_path.stat().st_size,
    }


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model_dir", type=pathlib.Path)
    parser.add_argument("output_dir", type=pathlib.Path)
    parser.add_argument("--name", default=None)
    parser.add_argument(
        "--flip-v",
        dest="flip_v",
        action="store_true",
        default=True,
        help="write vt with bottom-left origin (OBJ convention); default",
    )
    parser.add_argument(
        "--no-flip-v",
        dest="flip_v",
        action="store_false",
        help="keep glTF top-left UV origin",
    )
    args = parser.parse_args(argv)

    try:
        stats = convert(args.model_dir, args.output_dir, args.name, args.flip_v)
    except ConvertError as error:
        print(f"convert failed: {error}", file=sys.stderr)
        return 1

    print(
        "{name}: vertices={vertices} normals={normals} uvs={uvs} triangles={triangles} "
        "obj={obj_bytes}B".format(**stats)
    )
    for record in stats["materials"]:
        texture = record["texture"] or "(no texture)"
        extra = ""
        if record.get("composited_alpha"):
            extra = f" rgba_from={record['composited_alpha']}"
        print(
            "  material {name}: tris={triangles} alpha={alpha_mode} texture={tex}{extra}".format(
                tex=texture, **{k: v for k, v in record.items() if k != "texture"}
                , extra=extra
            )
        )
    for warning in stats["warnings"]:
        print(f"  warning: {warning}", file=sys.stderr)
    print("  bbox_min={bbox_min}".format(**stats))
    print("  bbox_max={bbox_max}".format(**stats))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
