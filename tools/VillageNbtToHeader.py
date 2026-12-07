#!/usr/bin/env python3
"""
Converts Java Edition structure files (.nbt) for village pieces into a C++
header the game compiles in (no runtime NBT parsing needed).

Usage:
    python3 tools/VillageNbtToHeader.py \
        tools/structures/village/plains \
        handheld/src/world/level/levelgen/village/VillageStructures.h

What it does:
  * reads every .nbt file in the input folder (gzip'd or raw NBT)
  * maps each modern block state to a tile id + data value this game knows,
    substituting blocks the game doesn't have (see BLOCK_MAP below)
  * pre-computes the palette for all 4 rotations, so facing-dependent blocks
    (stairs, doors, beds, chests, furnaces, torches, logs, trapdoors) stay
    correct when a piece is rotated
  * reads jigsaw blocks to find each piece's entrance and street connectors
  * keeps chest loot table names, so a loot system can fill them later

Unknown blocks make the script stop, so a new .nbt never silently loses blocks.
Add an entry to BLOCK_MAP for them.

Piece conventions (true for all vanilla plains village pieces):
  * the building entrance jigsaw sits at x == 0, facing west
  * layer y == 0 is ground level
"""
import gzip
import os
import struct
import sys

# --------------------------------------------------------------------------
# Piece settings: how often each piece is chosen and how many a village may
# have. kind: 0 = building, 1 = village centre. raise: houses sit one block
# above the ground on a cobblestone foundation, so the entrance stairs aren't
# sunk into the ground.
# --------------------------------------------------------------------------
PIECES = {
    "plains_fountain_01":       dict(kind=1, weight=1, max=1),
    "plains_meeting_point_1":   dict(kind=1, weight=1, max=1),
    "plains_small_house_1":     dict(kind=0, weight=3, max=4, raise_=1),
    "plains_small_house_3":     dict(kind=0, weight=3, max=4, raise_=1),
    "plains_small_house_6":     dict(kind=0, weight=3, max=4, raise_=1),
    "plains_small_house_7":     dict(kind=0, weight=3, max=4, raise_=1),
    "plains_big_house_1":       dict(kind=0, weight=2, max=2, raise_=1),
    "plains_small_farm_1":      dict(kind=0, weight=3, max=4),
    "plains_library_1":         dict(kind=0, weight=1, max=1, raise_=1),
    "plains_butcher_shop_1":    dict(kind=0, weight=1, max=1, raise_=1),
    "plains_weaponsmith_1":     dict(kind=0, weight=1, max=1, raise_=1),
    "plains_armorer_house_1":   dict(kind=0, weight=1, max=1, raise_=1),
    "plains_stable_1":          dict(kind=0, weight=1, max=1),
}

# Tile ids used by this game (see handheld/src/world/level/tile/Tile.cpp)
AIR, GRASS, DIRT, COBBLE, PLANKS = 0, 2, 3, 4, 5
WATER_STILL, LAVA_STILL, GRAVEL, LOG = 9, 11, 13, 17
BED, ROSE, DANDELION = 26, 38, 37
DOUBLE_SLAB, SLAB, BRICKS, BOOKSHELF = 43, 44, 45, 47
TORCH, OAK_STAIRS, CHEST, WORKBENCH = 50, 53, 54, 58
WHEAT, FARMLAND, FURNACE, OAK_DOOR = 59, 60, 61, 64
COBBLE_STAIRS, FENCE, TRAPDOOR, GLASS_PANE = 67, 85, 96, 102
HAY_BALE, LANTERN, STONECUTTER = 157, 162, 245

SLAB_STONE, SLAB_WOOD = 0, 2

FACINGS = ["north", "east", "south", "west"]  # clockwise order


def rot_facing(f, k):
    if f not in FACINGS:
        return f
    return FACINGS[(FACINGS.index(f) + k) % 4]


def rot_props(props, k):
    """Rotate block state properties k * 90 degrees clockwise (seen from above)."""
    p = dict(props)
    if "facing" in p:
        p["facing"] = rot_facing(p["facing"], k)
    if "axis" in p and k % 2 == 1 and p["axis"] in ("x", "z"):
        p["axis"] = "z" if p["axis"] == "x" else "x"
    return p


def stairs(tile):
    def f(p):
        d = {"east": 0, "west": 1, "south": 2, "north": 3}[p["facing"]]
        if p.get("half") == "top":
            d |= 4
        return tile, d
    return f


def log(p):
    return LOG, {"y": 0, "x": 1, "z": 2}[p.get("axis", "y")] << 2


def slab(kind):
    def f(p):
        t = p.get("type", "bottom")
        if t == "double":
            return DOUBLE_SLAB, kind
        return SLAB, kind | (8 if t == "top" else 0)
    return f


def door(p):
    if p.get("half") == "upper":
        return OAK_DOOR, 8 | (1 if p.get("hinge") == "right" else 0)
    d = {"east": 0, "south": 1, "west": 2, "north": 3}[p["facing"]]
    if p.get("open") == "true":
        d |= 4
    return OAK_DOOR, d


def bed(p):
    d = {"south": 0, "west": 1, "north": 2, "east": 3}[p["facing"]]
    if p.get("part") == "head":
        d |= 8
    return BED, d


def facing_block(tile):
    # chest / furnace style: data is the Facing:: value of the front
    def f(p):
        return tile, {"north": 2, "south": 3, "west": 4, "east": 5}[p.get("facing", "north")]
    return f


def wall_torch(p):
    return TORCH, {"east": 1, "west": 2, "south": 3, "north": 4}[p["facing"]]


def trapdoor(p):
    d = {"north": 0, "south": 1, "west": 2, "east": 3}[p["facing"]]
    if p.get("open") == "true":
        d |= 4
    if p.get("half") == "top":
        d |= 8
    return TRAPDOOR, d


def const(tile, data=0):
    return lambda p: (tile, data)


VOID = None  # leave whatever is in the world

# modern block name -> function(properties) -> (tile id, data) or VOID
BLOCK_MAP = {
    "air": const(AIR),
    "structure_void": lambda p: VOID,
    "cobblestone": const(COBBLE),
    "bricks": const(BRICKS),
    "oak_planks": const(PLANKS),
    "oak_log": log,
    "stripped_oak_log": log,
    "bookshelf": const(BOOKSHELF),
    "dirt": const(DIRT),
    "grass_block": const(GRASS),
    "dirt_path": const(GRAVEL),            # no path block: gravel like the roads
    "farmland": const(FARMLAND, 7),
    "glass_pane": const(GLASS_PANE),
    "iron_bars": const(GLASS_PANE),        # no iron bars
    "hay_block": const(HAY_BALE),
    "water": const(WATER_STILL),
    "lava": const(LAVA_STILL),
    "oak_fence": const(FENCE),
    "cobblestone_wall": const(FENCE),      # no walls
    "oak_stairs": stairs(OAK_STAIRS),
    "cobblestone_stairs": stairs(COBBLE_STAIRS),
    "oak_slab": slab(SLAB_WOOD),
    "smooth_stone_slab": slab(SLAB_STONE),
    "smooth_stone": const(DOUBLE_SLAB, SLAB_STONE),
    "oak_door": door,
    "oak_trapdoor": trapdoor,
    "white_bed": bed,
    "yellow_bed": bed,
    "chest": facing_block(CHEST),
    "furnace": facing_block(FURNACE),
    "blast_furnace": facing_block(FURNACE),  # no blast furnace
    "smoker": facing_block(FURNACE),         # no smoker
    "torch": const(TORCH, 5),
    "wall_torch": wall_torch,
    "wheat": lambda p: (WHEAT, int(p.get("age", "7"))),
    "poppy": const(ROSE),
    "dandelion": const(DANDELION),
    "potted_dandelion": const(AIR),          # no flower pots
    "oak_pressure_plate": const(AIR),        # no pressure plates
    "bell": const(LANTERN, 0),               # no bell: standing lantern
    "lectern": const(BOOKSHELF),             # no lectern
    "composter": const(WORKBENCH),           # no composter
    "grindstone": const(STONECUTTER),        # no grindstone
}


# --------------------------------------------------------------------------
# NBT reading
# --------------------------------------------------------------------------
def read_nbt(path):
    raw = open(path, "rb").read()
    try:
        raw = gzip.decompress(raw)
    except OSError:
        pass
    pos = [0]

    def u(fmt):
        v = struct.unpack_from(">" + fmt, raw, pos[0])[0]
        pos[0] += struct.calcsize(">" + fmt)
        return v

    def s():
        n = u("H")
        v = raw[pos[0]:pos[0] + n].decode("utf8")
        pos[0] += n
        return v

    def payload(t):
        if t == 1: return u("b")
        if t == 2: return u("h")
        if t == 3: return u("i")
        if t == 4: return u("q")
        if t == 5: return u("f")
        if t == 6: return u("d")
        if t == 7:
            n = u("i"); v = raw[pos[0]:pos[0] + n]; pos[0] += n; return v
        if t == 8: return s()
        if t == 9:
            et = u("b"); n = u("i"); return [payload(et) for _ in range(n)]
        if t == 10:
            r = {}
            while True:
                tt = u("b")
                if tt == 0:
                    return r
                k = s()
                r[k] = payload(tt)
        if t == 11:
            n = u("i"); return [u("i") for _ in range(n)]
        if t == 12:
            n = u("i"); return [u("q") for _ in range(n)]
        raise ValueError("bad tag %d" % t)

    t = u("b")
    s()
    return payload(t)


def state_name(st):
    return (st.get("Name") or st.get("id")).replace("minecraft:", "")


def state_props(st):
    return dict(st.get("Properties") or st.get("properties") or {})


def parse_state_string(text):
    """'minecraft:oak_stairs[facing=east,half=bottom]' -> (name, props)"""
    name, props = text, {}
    if "[" in text:
        name, rest = text.split("[", 1)
        for kv in rest.rstrip("]").split(","):
            if "=" in kv:
                k, v = kv.split("=", 1)
                props[k] = v
    return name.replace("minecraft:", ""), props


def map_block(name, props, k, where):
    fn = BLOCK_MAP.get(name)
    if fn is None:
        sys.exit("error: block '%s' (%s) has no mapping, add it to BLOCK_MAP" % (name, where))
    r = fn(rot_props(props, k))
    if r is None:
        return 0xFFFF
    tile, data = r
    return tile | (data << 8)


ORIENT_DIR = {"west": 3, "north": 0, "east": 1, "south": 2}  # same order as FACINGS


def convert(path):
    name = os.path.splitext(os.path.basename(path))[0]
    n = read_nbt(path)
    sx, sy, sz = n["size"]
    palette = n.get("palette") or n["palettes"][0]

    # resolve each block (jigsaws become their final state)
    cells = {}
    entrance = None
    connectors = []
    chests = []
    for b in n["blocks"]:
        x, y, z = b["pos"]
        st = palette[b["state"]]
        nm, pr = state_name(st), state_props(st)
        nbt = b.get("nbt", {})
        if nm == "jigsaw":
            jname = nbt.get("name", "").replace("minecraft:", "")
            orient = pr.get("orientation", "")
            if jname == "building_entrance":
                entrance = (x, y, z)
                if not orient.startswith("west"):
                    sys.exit("error: %s entrance must face west (got %s)" % (name, orient))
            elif jname == "street" and orient.split("_")[0] in ORIENT_DIR:
                connectors.append((x, z, ORIENT_DIR[orient.split("_")[0]]))
            nm, pr = parse_state_string(nbt.get("final_state", "minecraft:air"))
        if nm == "chest":
            chests.append((x, y, z, nbt.get("LootTable", "").replace("minecraft:", "")))
        cells[(x, y, z)] = (nm, pr)

    cfg = PIECES.get(name)
    if cfg is None:
        sys.exit("error: %s is not listed in PIECES" % name)
    if cfg["kind"] == 0 and entrance is None:
        sys.exit("error: building %s has no building_entrance jigsaw" % name)
    if cfg["kind"] == 1 and not connectors:
        sys.exit("error: centre %s has no street jigsaws" % name)

    # unique states -> palette index (index 255 == void)
    states = []
    index = {}
    grid = []
    for y in range(sy):
        for z in range(sz):
            for x in range(sx):
                c = cells.get((x, y, z))
                if c is None:
                    grid.append(255)
                    continue
                key = (c[0], tuple(sorted(c[1].items())))
                if key not in index:
                    index[key] = len(states)
                    states.append(c)
                grid.append(index[key])
    if len(states) > 254:
        sys.exit("error: %s uses too many block states" % name)

    pals = []
    for k in range(4):
        pals.append([map_block(nm, pr, k, name) for nm, pr in states])
    # entries that map to void become void cells
    for i, v in enumerate(pals[0]):
        if v == 0xFFFF:
            grid = [255 if g == i else g for g in grid]

    return dict(name=name, cfg=cfg, size=(sx, sy, sz), entrance=entrance,
                connectors=connectors, chests=chests, grid=grid, pals=pals)


def emit(pieces, out):
    L = []
    w = L.append
    w("// GENERATED by tools/VillageNbtToHeader.py - do not edit by hand.")
    w("// Source: tools/structures/village/plains/*.nbt")
    w("#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_VILLAGE__VillageStructures_H__")
    w("#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_VILLAGE__VillageStructures_H__")
    w("")
    w("// Cell value 255 = structure void (leave the world untouched).")
    w("// Palette entry = tile id | (data << 8), one palette per clockwise rotation.")
    w("// Grid order: index = (y * sz + z) * sx + x")
    w("")
    w("struct VillageConnector { unsigned char x, z, dir; }; // dir: 0=N 1=E 2=S 3=W (outward)")
    w("struct VillageChest { unsigned char x, y, z; const char* lootTable; };")
    w("struct VillagePieceDef {")
    w("    const char* name;")
    w("    int kind;          // 0 = building, 1 = village centre")
    w("    int weight, maxCount;")
    w("    int sx, sy, sz;")
    w("    int entranceZ;     // entrance is at x = 0 on the west side")
    w("    int raise;         // blocks above the ground (cobblestone foundation)")
    w("    const unsigned char* cells;")
    w("    const unsigned short* palette; // 4 * paletteSize entries")
    w("    int paletteSize;")
    w("    const VillageConnector* connectors; int connectorCount;")
    w("    const VillageChest* chests; int chestCount;")
    w("};")
    w("")
    for p in pieces:
        n = p["name"]
        w("static const unsigned char village_%s_cells[%d] = {" % (n, len(p["grid"])))
        for i in range(0, len(p["grid"]), 32):
            w("    " + ",".join(str(v) for v in p["grid"][i:i + 32]) + ",")
        w("};")
        flat = [v for pal in p["pals"] for v in pal]
        w("static const unsigned short village_%s_palette[%d] = {" % (n, len(flat)))
        for k in range(4):
            w("    " + ",".join("0x%04x" % v for v in p["pals"][k]) + ",")
        w("};")
        if p["connectors"]:
            w("static const VillageConnector village_%s_connectors[] = { %s };" % (
                n, ", ".join("{%d,%d,%d}" % c for c in p["connectors"])))
        if p["chests"]:
            w("static const VillageChest village_%s_chests[] = { %s };" % (
                n, ", ".join('{%d,%d,%d,"%s"}' % c for c in p["chests"])))
        w("")
    w("static const VillagePieceDef VILLAGE_PIECES[] = {")
    for p in pieces:
        n, c = p["name"], p["cfg"]
        sx, sy, sz = p["size"]
        ez = p["entrance"][2] if p["entrance"] else 0
        conn = ("village_%s_connectors, %d" % (n, len(p["connectors"]))) if p["connectors"] else "0, 0"
        ch = ("village_%s_chests, %d" % (n, len(p["chests"]))) if p["chests"] else "0, 0"
        w('    { "%s", %d, %d, %d, %d, %d, %d, %d, %d, village_%s_cells, village_%s_palette, %d, %s, %s },' % (
            n, c["kind"], c["weight"], c["max"], sx, sy, sz, ez, c.get("raise_", 0), n, n, len(p["pals"][0]), conn, ch))
    w("};")
    w("static const int VILLAGE_PIECE_COUNT = %d;" % len(pieces))
    w("")
    w("#endif")
    with open(out, "w") as f:
        f.write("\n".join(L) + "\n")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, out = sys.argv[1], sys.argv[2]
    files = sorted(f for f in os.listdir(src) if f.endswith(".nbt"))
    pieces = [convert(os.path.join(src, f)) for f in files]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    emit(pieces, out)
    for p in pieces:
        print("%-28s size %-12s chests %d" % (p["name"], "x".join(map(str, p["size"])), len(p["chests"])))
    print("wrote", out)


if __name__ == "__main__":
    main()
